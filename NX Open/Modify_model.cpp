#include <stdio.h>
#include <stdlib.h>
#include <windows.h>        // for GetLastError
#include <string.h>         // for strcmp
#include <uf.h>
#include <uf_part.h>
#include <uf_modl_expressions.h>
#include <uf_modl.h>
#include <string>
#include <vector>
#include <map>
#include <fstream>
#include <sstream>
#include <utility>

// Structure to store part paths and their expression information
struct PartInfo {
    std::string partPath;  // CSV "Part_Path" column
    std::vector<std::pair<std::string, std::string>> expressions;
};

// Structure to store Initial_File information
struct InitialFileInfo {
    std::string assemblyName;    // Assembly filename from CSV
};

// Read the "Initial_File" row from the CSV
bool getInitialFileInfo(const std::string& csvPath, InitialFileInfo& info) {
    std::ifstream file(csvPath.c_str());
    if (!file.is_open()) return false;

    std::string line;
    bool header = true;
    while (std::getline(file, line)) {
        if (header) { header = false; continue; }
        std::vector<std::string> tok;
        size_t pos = 0, comma;
        while (true) {
            comma = line.find(',', pos);
            if (comma == std::string::npos) {
                tok.push_back(line.substr(pos));
                break;
            }
            tok.push_back(line.substr(pos, comma - pos));
            pos = comma + 1;
        }
        if (tok.size() >= 2 && tok[0] == "Initial_File") {
            info.assemblyName = tok[1];
            file.close();
            return true;
        }
    }
    file.close();
    return false;
}

// Split a CSV line into fields
std::vector<std::string> splitLine(const std::string& line) {
    std::vector<std::string> tok;
    size_t pos = 0, comma;
    while (true) {
        comma = line.find(',', pos);
        if (comma == std::string::npos) {
            tok.push_back(line.substr(pos));
            break;
        }
        tok.push_back(line.substr(pos, comma - pos));
        pos = comma + 1;
    }
    return tok;
}

int main(int argc, char* argv[]) {
    // Argument format: -i <CSV file path>
    if (argc < 3 || strcmp(argv[1], "-i") != 0) {
        printf("Usage: %s -i <CSV file path>\n", argv[0]);
        return 1;
    }
    const char* csvFile = argv[2];

    if (UF_initialize() != 0) {
        printf("Failed to initialize NX Open\n");
        return 1;
    }

    InitialFileInfo initInfo;
    if (!getInitialFileInfo(csvFile, initInfo)) {
        printf("Initial_File information not found\n");
        UF_terminate();
        return 1;
    }

    std::ifstream fin(csvFile);
    if (!fin.is_open()) {
        printf("Unable to open CSV file: %s\n", csvFile);
        UF_terminate();
        return 1;
    }

    // Group by folder path
    std::map<std::string, std::vector<PartInfo>> groups;
    std::string line;
    bool header = true;
    while (std::getline(fin, line)) {
        if (header) { header = false; continue; }
        auto tok = splitLine(line);
        if (tok.size() < 3 || tok[0] == "Initial_File") continue;

        std::string folderPath = tok[0];
        PartInfo pi;
        pi.partPath = tok[2];
        for (size_t i = 4; i + 1 < tok.size(); i += 2) {
            if (!tok[i].empty() && !tok[i+1].empty()) {
                pi.expressions.emplace_back(tok[i], tok[i+1]);
            }
        }
        groups[folderPath].push_back(pi);
    }
    fin.close();

    // Process each folder group
    for (auto& entry : groups) {
        const std::string& folderPath = entry.first;
        auto& parts = entry.second;
        printf("\n=== Processing folder: %s ===\n", folderPath.c_str());

        // Modify parts
        for (auto& partInfo : parts) {
            std::string fullPart = folderPath + "\\" + partInfo.partPath;
            tag_t partTag = NULL_TAG;
            UF_PART_load_status_t st;
            if (UF_PART_open(fullPart.c_str(), &partTag, &st) == 0) {
                printf("Opening part: %s\n", fullPart.c_str());
                for (auto& exp : partInfo.expressions) {
                    char cmd[256];
                    sprintf_s(cmd, sizeof(cmd), "%s=%s", exp.first.c_str(), exp.second.c_str());
                    if (UF_MODL_edit_exp(cmd) == 0)
                        printf("  Edited: %s\n", cmd);
                    else
                        printf("  Edit failed: %s\n", cmd);
                }
                if (UF_MODL_update() == 0) UF_PART_save();
                UF_PART_close(partTag, 1, 1);
                printf("  Part closed\n");
            } else {
                printf("Failed to open: %s\n", fullPart.c_str());
            }
        }

        // Open and close the assembly
        std::string asmPath = folderPath + "\\" + initInfo.assemblyName;
        tag_t asmTag = NULL_TAG;
        UF_PART_load_status_t st2;
        if (UF_PART_open(asmPath.c_str(), &asmTag, &st2) == 0) {
            printf("Opening assembly: %s\n", asmPath.c_str());
            UF_PART_close(asmTag, 1, 1);
        } else {
            printf("Failed to open assembly: %s\n", asmPath.c_str());
        }
    }

    UF_terminate();
    printf("\nAll processing complete\n");
    return 0;
}
