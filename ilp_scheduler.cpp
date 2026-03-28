#include "ilp_scheduler.h"
#include <iostream>
#include <cmath>
#include <algorithm>

using namespace std;

ILPScheduler::ILPScheduler() 
    : resource_and(1), resource_or(1), resource_not(1), max_latency(10) {}

void ILPScheduler::ILP_addOperation(int id, int type, int asap, int alap) {
    operations.push_back({id, type, 1, asap, alap});
}

void ILPScheduler::ILP_addEdge(int from, int to, int delay) {
    edges.push_back({from, to, delay});
}

void ILPScheduler::ILP_setResourceLimits(int and_res, int or_res, int not_res) {
    resource_and = and_res;
    resource_or = or_res;
    resource_not = not_res;
}

void ILPScheduler::ILP_setMaxLatency(int max_lat) {
    max_latency = max_lat;
}

ILPScheduleResult ILPScheduler::ILP_solveILP() {
    try {
        GRBEnv env = GRBEnv();
        GRBModel model = GRBModel(env);
        model.set(GRB_StringAttr_ModelName, "ILP_Scheduling");
        model.getEnv().set(GRB_IntParam_OutputFlag, 0);  // Suppress solver output

        
        int N = operations.size();
        
        // ===== CREATE BINARY VARIABLES =====
        // x[i][l] = 1 if operation i starts at step l (0-based)
        vector<vector<GRBVar>> x(N);
        
        for (int i = 0; i < N; i++) {
            x[i].resize(max_latency);
            int asap = operations[i].asap - 1;  // Convert 1-based to 0-based
            int alap = operations[i].alap - 1;  // Convert 1-based to 0-based
            
            for (int l = 0; l < max_latency; l++) {
                // Set bounds based on ASAP/ALAP (0-based)
                double lb = 0.0;
                double ub = (l >= asap && l <= alap) ? 1.0 : 0.0;
                
                string varName = "x_" + to_string(i) + "_" + to_string(l);
                x[i][l] = model.addVar(lb, ub, 0.0, GRB_BINARY, varName);
            }
        }
        model.update();
        
        // ===== UNIQUE START TIME CONSTRAINTS =====
        // For each operation, exactly one start time
        for (int i = 0; i < N; i++) {
            GRBLinExpr unique_expr = 0;
            int asap = operations[i].asap - 1;  // Convert 1-based to 0-based
            int alap = operations[i].alap - 1;  // Convert 1-based to 0-based
            
            for (int l = max(0, asap); l <= alap && l < max_latency; l++) {
                unique_expr += x[i][l];
            }
            model.addConstr(unique_expr == 1.0, "unique_" + to_string(i));
        }
        
        // ===== START TIME CALCULATIONS =====
        // t[i] = sum((l+1) * x[i][l]) for all l (convert 0-based to 1-based time)
        vector<GRBLinExpr> t(N);
        for (int i = 0; i < N; i++) {
            t[i] = 0;
            int asap = operations[i].asap - 1;  // Convert 1-based to 0-based
            int alap = operations[i].alap - 1;  // Convert 1-based to 0-based
            
            for (int l = max(0, asap); l <= alap && l < max_latency; l++) {
                t[i] += (l + 1) * x[i][l];  // +1 to convert back to 1-based time
            }
        }
        
        // ===== DEPENDENCY CONSTRAINTS =====
        // For each edge (vj, vi) with delay dj: t[i] >= t[j] + dj
        for (const auto& edge : edges) {
            int j = edge.from;
            int i = edge.to;
            int delay = edge.delay;
            
            if (j < N && i < N) {
                GRBLinExpr dep_expr = t[i] - t[j];
                model.addConstr(dep_expr >= delay, 
                              "dep_" + to_string(j) + "_" + to_string(i));
            }
        }
        
        // ===== RESOURCE CONSTRAINTS =====
        // For each step l and resource type, limit concurrent operations
        int resource_limits[3] = {resource_and, resource_or, resource_not};
        
        for (int l = 0; l < max_latency; l++) {
            // For each resource type (0=AND, 1=OR, 2=NOT)
            for (int res_type = 0; res_type < 3; res_type++) {
                GRBLinExpr resource_expr = 0;
                
                // Sum all operations of this type that START at step l
                // Since latency is 1, operation running at step l = operation starting at step l
                for (int i = 0; i < N; i++) {
                    if (operations[i].type == res_type) {
                        resource_expr += x[i][l];
                    }
                }
                
                if (resource_limits[res_type] > 0) {
                    model.addConstr(resource_expr <= resource_limits[res_type],
                                  "res_" + to_string(res_type) + "_" + to_string(l));
                }
            }
        }
        
        // ===== OBJECTIVE FUNCTION =====
        // Minimize maximum completion time across all operations
        // Since latency = 1 for all ops: Latency = max(t[i]) across all operations
        // We create a continuous variable for the maximum and minimize it
        GRBVar max_time = model.addVar(1.0, GRB_INFINITY, 0.0, GRB_CONTINUOUS, "max_time");
        
        for (int i = 0; i < N; i++) {
            int asap = operations[i].asap - 1;
            int alap = operations[i].alap - 1;
            
            GRBLinExpr op_time = 0;
            for (int l = max(0, asap); l <= alap && l < max_latency; l++) {
                op_time += (l + 1) * x[i][l];
            }
            
            // max_time >= t[i] for all i
            model.addConstr(max_time >= op_time, "max_" + to_string(i));
        }
        
        model.setObjective((GRBLinExpr)max_time, GRB_MINIMIZE);
        
        // ===== OPTIMIZE =====
        model.optimize();
        
        // ===== EXTRACT SOLUTION =====
        ILPScheduleResult result = ILP_extractSolution(model, x);
        return result;
        
    } catch(const GRBException& e) {
        cout << "Gurobi error: " << e.getErrorCode() << endl;
        cout << e.getMessage() << endl;
        return ILPScheduleResult{-1, {}};
    } catch(...) {
        cout << "Unknown error occurred" << endl;
        return ILPScheduleResult{-1, {}};
    }
}

ILPScheduleResult ILPScheduler::ILP_extractSolution(GRBModel& model, 
                                                     vector<vector<GRBVar>>& x) {
    ILPScheduleResult result;
    result.latency = -1;
    
    int optimstatus = model.get(GRB_IntAttr_Status);
    
    if (optimstatus == GRB_OPTIMAL) {
        // Extract all start times first
        int N = operations.size();
        vector<int> start_times(N, -1);
        int actual_max_cycle = 0;
        
        for (int i = 0; i < N; i++) {
            for (int l = 0; l < max_latency; l++) {
                double val = x[i][l].get(GRB_DoubleAttr_X);
                if (val > 0.5) {  // Binary variable is 1
                    int time_step = l + 1;  // Convert 0-based index to 1-based time
                    start_times[i] = time_step;
                    // Since each op has latency=1, it completes in the same cycle
                    actual_max_cycle = max(actual_max_cycle, time_step);
                    break;  // Found start time
                }
            }
        }
        
        // Set latency to actual maximum cycle
        result.latency = actual_max_cycle;
        
        // Initialize schedule: schedule[step][type][operations]
        // Only allocate up to the actual maximum cycle used
        result.schedule.resize(result.latency + 1);
        for (int i = 0; i <= result.latency; i++) {
            result.schedule[i].resize(3);  // 3 types: AND, OR, NOT
        }
        
        // Populate schedule
        for (int i = 0; i < N; i++) {
            if (start_times[i] > 0 && start_times[i] <= result.latency) {
                int type = operations[i].type;
                int time_step = start_times[i];
                result.schedule[time_step][type].push_back(i);
            }
        }
        
    } else if (optimstatus == GRB_INFEASIBLE) {
        cout << "Model is infeasible!" << endl;
    } else if (optimstatus == GRB_INF_OR_UNBD) {
        cout << "Model is infeasible or unbounded!" << endl;
    } else {
        cout << "Optimization status: " << optimstatus << endl;
    }
    
    return result;
}