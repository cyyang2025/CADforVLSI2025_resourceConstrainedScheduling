#include "blif_parser.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <algorithm>

// Utility function to trim whitespace from strings
std::string trim(const std::string& s) {
    size_t start = s.find_first_not_of(" \t\r\n");
    size_t end = s.find_last_not_of(" \t\r\n");
    return (start == std::string::npos) ? "" : s.substr(start, end - start + 1);
}

// Utility function to split a line into tokens
std::vector<std::string> split(const std::string& line) {
    std::istringstream iss(line);
    std::vector<std::string> tokens;
    std::string token;
    while (iss >> token) tokens.push_back(token);
    return tokens;
}

// Detect operation type (AND, OR, NOT) from logic cover
std::string detect_operation(const BLIFNode& node) {
    size_t n_inputs = node.inputs.size();
    const auto& cover = node.logic_cover;

    // Handle NOT gate (one input)
    if (n_inputs == 1 && cover.size() == 1) {
        std::string line = trim(cover[0]);
        if (line.size() == 3 && line[1] == ' ') {
            if ((line[0] == '0' && line[2] == '1') || (line[0] == '1' && line[2] == '0')) {
                return "NOT";
            }
        }
    }

    // Check for AND gate - only one line with all '1's inputs, output = 1
    if (cover.size() == 1) {
        std::string line = trim(cover[0]);
        if (line.size() == n_inputs + 2) {
            bool all_ones = true;
            for (size_t i = 0; i < n_inputs; ++i) {
                if (line[i] != '1') {
                    all_ones = false;
                    break;
                }
            }
            if (all_ones && line.back() == '1') {
                return "AND";
            }
        }
    }

    // Check for OR gate - multiple rows, each with output '1'
    // Each row should represent a case where at least one input is '1'
    bool is_or = true;
    if (cover.size() >= n_inputs) {
        for (const auto& line : cover) {
            std::string l = trim(line);
            
            // Check format: should have n_inputs chars + space + 1 output char
            if (l.size() != n_inputs + 2) {
                is_or = false;
                break;
            }
            
            // Output must be '1'
            if (l.back() != '1') {
                is_or = false;
                break;
            }
            
            // Count '1's in input plane (dashes and 0's are allowed)
            int ones = 0;
            for (size_t i = 0; i < n_inputs; ++i) {
                if (l[i] == '1') ++ones;
                else if (l[i] != '0' && l[i] != '-') {
                    is_or = false;
                    break;
                }
            }
            
            // For OR: at least one input should be '1' in each row
            if (ones == 0) {
                is_or = false;
                break;
            }
            
            if (!is_or) break;
        }
    } else {
        is_or = false;
    }
    
    if (is_or) return "OR";

    return "UNKNOWN";
}


// Main parsing function to read BLIF file
BLIFCircuit parse_blif(const std::string& filename) {
    BLIFCircuit circuit;
    std::ifstream fin(filename);
    if (!fin.is_open()) {
        std::cerr << "Error: Cannot open BLIF file: " << filename << "\n";
        exit(1);
    }

    std::string line;
    bool in_names = false;
    BLIFNode curr_node;
    
    while (std::getline(fin, line)) {
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;

        auto tokens = split(line);
        if (tokens.empty()) continue;

        if (tokens[0] == ".model") {
            if (tokens.size() > 1)
                circuit.model_name = tokens[1];
        } 
        else if (tokens[0] == ".inputs") {
            for (size_t i = 1; i < tokens.size(); ++i)
                circuit.inputs.push_back(tokens[i]);
        } 
        else if (tokens[0] == ".outputs") {
            for (size_t i = 1; i < tokens.size(); ++i)
                circuit.outputs.push_back(tokens[i]);
        } 
        else if (tokens[0] == ".names") {
            // Finalize previous node if exists
            if (in_names) {
                curr_node.operation = detect_operation(curr_node);
                circuit.nodes.push_back(curr_node);
            }
            
            in_names = true;
            curr_node.inputs.clear();
            curr_node.logic_cover.clear();
            
            for (size_t i = 1; i < tokens.size() - 1; ++i)
                curr_node.inputs.push_back(tokens[i]);
            curr_node.output = tokens.back();
        } 
        else if (tokens[0] == ".end") {
            if (in_names) {
                curr_node.operation = detect_operation(curr_node);
                circuit.nodes.push_back(curr_node);
                in_names = false;
            }
            break;
        } 
        else if (in_names) {
            // Add to current node's logic cover
            curr_node.logic_cover.push_back(line);
        }
    }
    
    fin.close();

    // Handle last node if file does not end with .end
    if (in_names) {
        curr_node.operation = detect_operation(curr_node);
        circuit.nodes.push_back(curr_node);
    }

    return circuit;
}
