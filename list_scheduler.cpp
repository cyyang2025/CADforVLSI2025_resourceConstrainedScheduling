#include "list_scheduler.h"
#include <algorithm>
#include <iostream>
#include <limits>
#include <climits>
#include <queue>

Scheduler::Scheduler(const BLIFCircuit& circuit) : circuit(circuit) {
    for (const auto& node : circuit.nodes) {
        node_map[node.output] = node;
    }
    buildDependencyGraph();
}

void Scheduler::buildDependencyGraph() {
    for (const auto& node : circuit.nodes) {
        dependencies[node.output] = node.inputs;
        for (const auto& input : node.inputs) {
            if (node_map.find(input) != node_map.end()) {
                dependents[input].push_back(node.output);
            }
        }
    }
}

std::vector<std::string> Scheduler::List_getReadyOperations(
    const std::set<std::string>& scheduled,
    int current_time,
    const std::map<std::string, int>& operation_schedule) {
    
    std::vector<std::string> ready;
    
    for (const auto& node : circuit.nodes) {
        if (scheduled.find(node.output) != scheduled.end()) {
            continue;
        }
        
        bool all_deps_ready = true;
        for (const auto& input : node.inputs) {
            if (node_map.find(input) != node_map.end()) {
                auto it = operation_schedule.find(input);
                if (it == operation_schedule.end()) {
                    all_deps_ready = false;
                    break;
                }
                if (it->second >= current_time) {
                    all_deps_ready = false;
                    break;
                }
            }
        }
        
        if (all_deps_ready) {
            ready.push_back(node.output);
        }
    }
    
    return ready;
}

int Scheduler::List_countOperationsInProgress(
    const std::string& op_type,
    int time_step,
    const std::map<std::string, int>& operation_schedule) {
    
    int count = 0;
    for (const auto& pair : operation_schedule) {
        const auto& node = node_map[pair.first];
        if (node.operation == op_type && pair.second == time_step) {
            count++;
        }
    }
    return count;
}

bool Scheduler::List_isOperationTypeSupported(const std::string& op_type) const {
    return op_type == "AND" || op_type == "OR" || op_type == "NOT";
}

int Scheduler::List_getOperationTypeIndex(const std::string& op_type) const {
    if (op_type == "AND") return 0;
    if (op_type == "OR") return 1;
    if (op_type == "NOT") return 2;
    return -1;
}

ScheduleResult Scheduler::List_scheduleGreedy(
    const std::vector<int>& resources,
    const std::vector<std::string>& operation_priority) {
    
    ScheduleResult result;
    result.latency = 0;
    
    std::set<std::string> scheduled;
    std::map<std::string, int> operation_schedule;
    
    std::map<std::string, int> priority_map;
    for (size_t i = 0; i < operation_priority.size(); ++i) {
        priority_map[operation_priority[i]] = static_cast<int>(i);
    }
    
    result.schedule.push_back(std::vector<std::vector<std::string>>(3));
    
    size_t current_time = 1;
    const size_t MAX_ITERATIONS = 100000;
    size_t iterations = 0;
    
    while (scheduled.size() < circuit.nodes.size() && iterations < MAX_ITERATIONS) {
        iterations++;
        
        std::vector<std::string> ready = List_getReadyOperations(scheduled, static_cast<int>(current_time), operation_schedule);
        
        if (ready.empty()) {
            current_time++;
            if (current_time > result.schedule.size()) {
                result.schedule.push_back(std::vector<std::vector<std::string>>(3));
            }
            continue;
        }
        
        std::sort(ready.begin(), ready.end(), [&](const std::string& a, const std::string& b) {
            int priority_a = priority_map.count(a) ? priority_map[a] : 1000000;
            int priority_b = priority_map.count(b) ? priority_map[b] : 1000000;
            return priority_a < priority_b;
        });
        
        for (const auto& op_name : ready) {
            const auto& node = node_map[op_name];
            const auto& op_type = node.operation;
            
            if (!List_isOperationTypeSupported(op_type)) {
                continue;
            }
            
            int op_index = List_getOperationTypeIndex(op_type);
            int current_count = List_countOperationsInProgress(op_type, static_cast<int>(current_time), operation_schedule);
            
            if (current_count < resources[op_index]) {
                operation_schedule[op_name] = static_cast<int>(current_time);
                scheduled.insert(op_name);
                
                while (current_time > result.schedule.size()) {
                    result.schedule.push_back(std::vector<std::vector<std::string>>(3));
                }
                
                result.schedule[current_time - 1][op_index].push_back(op_name);
                result.latency = std::max(result.latency, static_cast<int>(current_time));
            }
        }
        
        current_time++;
    }
    
    result.operation_schedule = operation_schedule;
    return result;
}

// Enhanced List Scheduling with Tree Analysis
ScheduleResult Scheduler::List_scheduleHeuristic(const std::vector<int>& resources) {
    
    // STEP 1: Compute ASAP and ALAP for mobility
    std::map<std::string, int> asap, alap;
    
    // ASAP: schedule as soon as possible
    for (const auto& node : circuit.nodes) {
        asap[node.output] = 1;
        for (const auto& input : node.inputs) {
            if (node_map.find(input) != node_map.end()) {
                asap[node.output] = std::max(asap[node.output], asap[input] + 1);
            }
        }
    }
    
    int max_time = 0;
    for (const auto& pair : asap) {
        max_time = std::max(max_time, pair.second);
    }
    
    // ALAP: schedule as late as possible
    for (const auto& pair : asap) {
        alap[pair.first] = max_time;
    }
    
    for (size_t i = 0; i < circuit.nodes.size(); ++i) {
        for (int j = circuit.nodes.size() - 1; j >= 0; --j) {
            const auto& node = circuit.nodes[j];
            int min_late = max_time + 1;
            if (!dependents[node.output].empty()) {
                for (const auto& dep : dependents[node.output]) {
                    min_late = std::min(min_late, alap[dep]);
                }
                alap[node.output] = min_late - 1;
            }
        }
    }
    
    // STEP 2: Build tree structures from outputs
    std::map<std::string, int> tree_id;
    std::map<std::string, int> tree_depth;
    int current_tree = 0;
    
    // Find output nodes (nodes with no dependents in circuit, or primary outputs)
    for (const auto& output : circuit.outputs) {
        if (tree_id.find(output) == tree_id.end()) {
            // BFS backward from this output
            std::queue<std::string> q;
            q.push(output);
            tree_id[output] = current_tree;
            tree_depth[output] = 0;
            
            while (!q.empty()) {
                std::string curr = q.front();
                q.pop();
                
                // Find predecessors (nodes that this depends on)
                if (node_map.find(curr) != node_map.end()) {
                    const auto& node = node_map[curr];
                    for (const auto& input : node.inputs) {
                        if (node_map.find(input) != node_map.end()) {
                            if (tree_id.find(input) == tree_id.end()) {
                                tree_id[input] = current_tree;
                                tree_depth[input] = tree_depth[curr] + 1;
                                q.push(input);
                            }
                        }
                    }
                }
            }
            current_tree++;
        }
    }
    
    // STEP 3: Apply priority sorting
    std::vector<std::string> all_ops;
    for (const auto& node : circuit.nodes) {
        all_ops.push_back(node.output);
    }
    
    // Sort by: mobility, then tree_id, then tree_depth (deeper first)
    std::sort(all_ops.begin(), all_ops.end(), [&](const std::string& a, const std::string& b) {
        int mobility_a = alap[a] - asap[a];
        int mobility_b = alap[b] - asap[b];
        
        if (mobility_a != mobility_b) {
            return mobility_a < mobility_b;  // Lower mobility has higher priority
        }
        
        // Same mobility: prefer operations from same tree
        if (tree_id[a] != tree_id[b]) {
            return tree_id[a] < tree_id[b];
        }
        
        // Same tree: prefer deeper operations (further from outputs)
        return tree_depth[a] > tree_depth[b];
    });
    
    // Schedule using the sorted priority list
    ScheduleResult result = List_scheduleGreedy(resources, all_ops);
    
    return result;
}

void Scheduler::printSchedule(const ScheduleResult& result) const {
    for (size_t i = 0; i < result.schedule.size(); ++i) {
        std::cout << (i + 1) << ": ";
        for (size_t j = 0; j < result.schedule[i].size(); ++j) {
            std::cout << "{";
            for (size_t k = 0; k < result.schedule[i][j].size(); ++k) {
                if (k > 0) std::cout << " ";
                std::cout << result.schedule[i][j][k];
            }
            std::cout << "} ";
        }
        std::cout << "\n";
    }
    
    std::cout << "LATENCY: " << result.latency << "\n";
    std::cout << "END\n";
}