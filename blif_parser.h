#ifndef BLIF_PARSER_H
#define BLIF_PARSER_H

#include <vector>
#include <string>

// Structure representing a single BLIF node (logic gate)
struct BLIFNode {
    std::string output;
    std::vector<std::string> inputs;
    std::vector<std::string> logic_cover;
    std::string operation; // AND, OR, NOT, or UNKNOWN
};

// Structure representing the entire BLIF circuit
struct BLIFCircuit {
    std::string model_name;
    std::vector<std::string> inputs;
    std::vector<std::string> outputs;
    std::vector<BLIFNode> nodes;
};

// Utility function declarations
std::string trim(const std::string& s);
std::vector<std::string> split(const std::string& line);

// Operation detection function
std::string detect_operation(const BLIFNode& node);

// Main parsing function
BLIFCircuit parse_blif(const std::string& filename);

#endif // BLIF_PARSER_H