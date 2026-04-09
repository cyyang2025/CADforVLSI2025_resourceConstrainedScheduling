// Include headers
#include "ilp_scheduler.h"
#include "list_scheduler.h"
#include "blif_parser.h"
#include <iostream>
#include <vector>
#include <map>
#include <string>
#include <algorithm>
#include <functional>

using namespace std;

struct Op {
    int id;
    int type;           // 0=AND, 1=OR, 2=NOT
    string name;        // operation name from BLIF
    vector<string> inputs;
};

struct BlifGraph {
    vector<Op> operations;
    map<string, int> signal_to_op;
    vector<int> outputs;
};

struct HeuristicResult {
    int latency;
    vector<int> start_time;
    vector<vector<vector<int>>> schedule;
};

BlifGraph adaptCircuitToGraph(const BLIFCircuit& circuit) {
    BlifGraph graph;
    for (size_t i = 0; i < circuit.nodes.size(); i++) {
        const auto& node = circuit.nodes[i];
        Op op;
        op.id = i;
        op.name = node.output;
        op.inputs = node.inputs;
        if (node.operation == "AND") op.type = 0;
        else if (node.operation == "OR") op.type = 1;
        else if (node.operation == "NOT") op.type = 2;
        
        graph.operations.push_back(op);
        graph.signal_to_op[node.output] = i;
    }
    
    for (const auto& output_name : circuit.outputs) {
        if (graph.signal_to_op.find(output_name) != graph.signal_to_op.end()) {
            graph.outputs.push_back(graph.signal_to_op[output_name]);
        }
    }
    return graph;
}

BLIFCircuit adaptGraphToCircuit(const BlifGraph& graph) {
    BLIFCircuit circuit;
    for (const auto& op : graph.operations) {
        BLIFNode node;
        node.output = op.name;
        node.inputs = op.inputs;
        if (op.type == 0) node.operation = "AND";
        else if (op.type == 1) node.operation = "OR";
        else node.operation = "NOT";
        circuit.nodes.push_back(node);
    }
    
    for (int out_id : graph.outputs) {
        if (out_id >= 0 && out_id < static_cast<int>(graph.operations.size())) {
            circuit.outputs.push_back(graph.operations[out_id].name);
        }
    }
    return circuit;
}

HeuristicResult convertScheduleResult(
    const ScheduleResult& sched_result,
    const BlifGraph& graph) {
    
    HeuristicResult result;
    result.latency = sched_result.latency;
    result.start_time.resize(graph.operations.size(), -1);
    
    // Allocate schedule: result.schedule[time_step][type]
    result.schedule.resize(result.latency + 1);
    for (int i = 0; i <= result.latency; i++) {
        result.schedule[i].resize(3);
    }
    
    // Build name-to-id map
    map<string, int> name_to_id;
    for (size_t i = 0; i < graph.operations.size(); i++) {
        name_to_id[graph.operations[i].name] = i;
    }
    
    for (size_t array_index = 0; array_index < sched_result.schedule.size(); array_index++) {
        int time_step = array_index + 1;  // Convert to 1-based time step
        
        if (time_step > result.latency) break;
        
        for (int type = 0; type < 3; type++) {
            for (const auto& op_name : sched_result.schedule[array_index][type]) {
                if (name_to_id.find(op_name) != name_to_id.end()) {
                    int op_id = name_to_id[op_name];
                    result.start_time[op_id] = time_step;
                    result.schedule[time_step][type].push_back(op_id);
                }
            }
        }
    }
    
    return result;
}

// ===== HEURISTIC SCHEDULER =====
HeuristicResult heuristicScheduling(const BlifGraph& graph, int and_res, int or_res, int not_res) {
    BLIFCircuit circuit = adaptGraphToCircuit(graph);
    Scheduler scheduler(circuit);
    vector<int> resources = {and_res, or_res, not_res};
    ScheduleResult sched_result = scheduler.List_scheduleHeuristic(resources);
    return convertScheduleResult(sched_result, graph);
}

// ===== EXACT SCHEDULER (ILP) =====
ILPScheduleResult exactScheduling(const BlifGraph& graph, int and_res, int or_res, int not_res, 
                                  const HeuristicResult& heuristic_result) {
    ILPScheduler ilp_scheduler;
    int N = static_cast<int>(graph.operations.size());
    
    // Calculate ASAP times
    vector<int> asap(N, 1);
    vector<bool> visited(N, false);
    
    std::function<int(int)> calcAsap = [&](int op_id) -> int {
        if (visited[op_id]) return asap[op_id];
        visited[op_id] = true;
        
        int max_input_asap = 0;
        for (const auto& input_sig : graph.operations[op_id].inputs) {
            if (graph.signal_to_op.find(input_sig) != graph.signal_to_op.end()) {
                int producer_id = graph.signal_to_op.at(input_sig);
                int producer_asap = calcAsap(producer_id);
                max_input_asap = std::max(max_input_asap, producer_asap);
            }
        }
        asap[op_id] = max_input_asap + 1;
        return asap[op_id];
    };
    
    for (int i = 0; i < N; i++) {
        calcAsap(i);
    }
    
    // Use heuristic latency as upper bound
    int max_latency = heuristic_result.latency;
    vector<int> alap(N, max_latency);
    
    // Calculate ALAP times
    vector<bool> visited_alap(N, false);
    std::function<int(int)> calcAlap = [&](int op_id) -> int {
        if (visited_alap[op_id]) return alap[op_id];
        visited_alap[op_id] = true;
        
        int min_consumer_alap = max_latency;
        for (int consumer_id = 0; consumer_id < N; consumer_id++) {
            for (const auto& input_sig : graph.operations[consumer_id].inputs) {
                if (graph.signal_to_op.find(input_sig) != graph.signal_to_op.end() &&
                    graph.signal_to_op.at(input_sig) == op_id) {
                    int consumer_alap = calcAlap(consumer_id);
                    min_consumer_alap = std::min(min_consumer_alap, consumer_alap - 1);
                }
            }
        }
        
        alap[op_id] = std::max(asap[op_id], min_consumer_alap);
        return alap[op_id];
    };
    
    for (int i = 0; i < N; i++) {
        calcAlap(i);
    }
    
    // Add operations and edges
    for (int i = 0; i < N; i++) {
        ilp_scheduler.ILP_addOperation(i, graph.operations[i].type, asap[i], alap[i]);
    }
    
    for (int i = 0; i < N; i++) {
        for (const auto& input_sig : graph.operations[i].inputs) {
            if (graph.signal_to_op.find(input_sig) != graph.signal_to_op.end()) {
                int producer_id = graph.signal_to_op.at(input_sig);
                ilp_scheduler.ILP_addEdge(producer_id, i, 1);
            }
        }
    }
    
    ilp_scheduler.ILP_setResourceLimits(and_res, or_res, not_res);
    ilp_scheduler.ILP_setMaxLatency(max_latency);
    
    ILPScheduleResult result = ilp_scheduler.ILP_solveILP();
    
    return result;
}

// ===== OUTPUT FORMATTING =====
void printSchedule(const string& label, int latency, const vector<vector<vector<int>>>& schedule, 
                   const BlifGraph& graph) {
    cout << label << endl;
    
    for (int step = 1; step <= latency && step < static_cast<int>(schedule.size()); step++) {
        cout << step << ": ";
        
        cout << "{";
        for (size_t i = 0; i < schedule[step][0].size(); i++) {
            if (i > 0) cout << " ";
            cout << graph.operations[schedule[step][0][i]].name;
        }
        cout << "} ";
        
        cout << "{";
        for (size_t i = 0; i < schedule[step][1].size(); i++) {
            if (i > 0) cout << " ";
            cout << graph.operations[schedule[step][1][i]].name;
        }
        cout << "} ";
        
        cout << "{";
        for (size_t i = 0; i < schedule[step][2].size(); i++) {
            if (i > 0) cout << " ";
            cout << graph.operations[schedule[step][2][i]].name;
        }
        cout << "}" << endl;
    }
    
    cout << "LATENCY: " << latency << endl;
    cout << "END" << endl;
}

// ===== MAIN =====
int main(int argc, char* argv[]) {
    if (argc < 6) {
        cerr << "Usage: mlrcs [-h|-e] BLIF_FILE AND_RES OR_RES NOT_RES" << endl;
        return 1;
    }
    
    string mode = argv[1];
    string blif_file = argv[2];
    int and_res = stoi(argv[3]);
    int or_res = stoi(argv[4]);
    int not_res = stoi(argv[5]);
    
    BLIFCircuit circuit = parse_blif(blif_file);
    if (circuit.nodes.empty()) {
        cerr << "Error: No operations parsed from BLIF file" << endl;
        return 1;
    }
    
    BlifGraph graph = adaptCircuitToGraph(circuit);
    
    BLIFCircuit circuit_for_heur = adaptGraphToCircuit(graph);
    Scheduler scheduler(circuit_for_heur);
    vector<int> resources = {and_res, or_res, not_res};
    ScheduleResult heuristic_sched_result = scheduler.List_scheduleHeuristic(resources);
    HeuristicResult heuristic_result = convertScheduleResult(heuristic_sched_result, graph);
    
    if (mode == "-h") {
        printSchedule("Heuristic Scheduling Result", heuristic_result.latency, heuristic_result.schedule, graph);
    } 
    else if (mode == "-e") {
        ILPScheduleResult ilp_result = exactScheduling(graph, and_res, or_res, not_res, 
                                                        heuristic_result);
        
        if (ilp_result.latency > 0) {
            printSchedule("ILP-based Scheduling Result", ilp_result.latency, ilp_result.schedule, graph);
        } else {
            cerr << "Error: ILP scheduling failed" << endl;
            return 1;
        }
    } else {
        cerr << "Error: Unknown mode '" << mode << "'" << endl;
        return 1;
    }
    
    return 0;
}
