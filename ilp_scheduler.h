#ifndef ILP_SCHEDULER_H
#define ILP_SCHEDULER_H

#include "gurobi_c++.h"
#include <vector>
#include <map>
#include <string>

struct Operation {
    int id;
    int type;           // 0=AND, 1=OR, 2=NOT
    int latency;        // cycles to complete (1 for all in this project)
    int asap;           // ASAP time
    int alap;           // ALAP time
};

struct Edge {
    int from;
    int to;
    int delay;          // latency of 'from' operation (always 1)
};

struct ILPScheduleResult {
    int latency;
    std::vector<std::vector<std::vector<int>>> schedule;  
    // schedule[step][type] = list of operations of type at step
};

class ILPScheduler {
private:
    std::vector<Operation> operations;
    std::vector<Edge> edges;
    int resource_and, resource_or, resource_not;
    int max_latency;
    
public:
    ILPScheduler();
    
    void ILP_addOperation(int id, int type, int asap, int alap);
    void ILP_addEdge(int from, int to, int delay);
    void ILP_setResourceLimits(int and_res, int or_res, int not_res);
    void ILP_setMaxLatency(int max_lat);
    
    ILPScheduleResult ILP_solveILP();
    
private:
    ILPScheduleResult ILP_extractSolution(GRBModel& model, 
                                          std::vector<std::vector<GRBVar>>& x);
};

#endif