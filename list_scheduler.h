#ifndef LIST_SCHEDULER_H
#define LIST_SCHEDULER_H

#include "blif_parser.h"
#include <vector>
#include <map>
#include <string>
#include <set>

struct ScheduleResult {
    int latency;
    std::vector<std::vector<std::vector<std::string>>> schedule;  
    // schedule[time_step][type] = list of operation names at time_step
    std::map<std::string, int> operation_schedule;  
    // operation_schedule[op_name] = start_time
};

class Scheduler {
private:
    BLIFCircuit circuit;
    std::map<std::string, BLIFNode> node_map;
    std::map<std::string, std::vector<std::string>> dependencies;
    std::map<std::string, std::vector<std::string>> dependents;
    
    void buildDependencyGraph();
    std::vector<std::string> List_getReadyOperations(
        const std::set<std::string>& scheduled,
        int current_time,
        const std::map<std::string, int>& operation_schedule);
    
    int List_countOperationsInProgress(
        const std::string& op_type,
        int time_step,
        const std::map<std::string, int>& operation_schedule);
    
    bool List_isOperationTypeSupported(const std::string& op_type) const;
    int List_getOperationTypeIndex(const std::string& op_type) const;
    
    ScheduleResult List_scheduleGreedy(
        const std::vector<int>& resources,
        const std::vector<std::string>& operation_priority);
    
public:
    Scheduler(const BLIFCircuit& circuit);
    
    ScheduleResult List_scheduleHeuristic(const std::vector<int>& resources);
    void printSchedule(const ScheduleResult& result) const;
};

#endif