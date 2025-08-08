#include <stdio.h>
#include <string.h>         // for strcmp
#include <uf.h>
#include <uf_part.h>
#include <uf_modl_expressions.h>
#include <uf_modl.h>

#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#define UF_CALL(X) if ((X) != 0) { \
    char err[133]; UF_get_fail_message((X), err); \
    printf("Call failed: %s\n", err); return 1; \
}

int main(int argc, char* argv[])
{
    if (argc < 3 || strcmp(argv[1], "-i") != 0) {
        printf("Usage: %s -i <CSV file path>\n", argv[0]);
        return 1;
    }

    const char* csvFile = argv[2];

    UF_CALL(UF_initialize());

    std::ifstream in(csvFile);
    if (!in.is_open()) {
        printf("Unable to open CSV file: %s\n", csvFile);
        UF_CALL(UF_terminate());
        return 1;
    }

    std::string line;
    // Skip the header line
    std::getline(in, line);

    while (std::getline(in, line)) {
        if (line.empty()) continue;

        // Parse CSV: first column is Part_Path, second column is Export
        std::istringstream ss(line);
        std::string partPath, exportPath;
        std::getline(ss, partPath, ',');
        std::getline(ss, exportPath, ',');
        if (partPath.empty() || exportPath.empty()) continue;

        printf("Opening part: %s\n", partPath.c_str());
        tag_t partTag = NULL_TAG;
        UF_PART_load_status_t loadStat;

        // Convert std::string to a modifiable char*
        std::vector<char> partBuf(partPath.begin(), partPath.end());
        partBuf.push_back('\0');
        UF_CALL(UF_PART_open(partBuf.data(), &partTag, &loadStat));

        printf("Exporting expressions to: %s\n", exportPath.c_str());
        std::vector<char> expBuf(exportPath.begin(), exportPath.end());
        expBuf.push_back('\0');
        UF_CALL(UF_MODL_export_exp(expBuf.data()));

        // Close the part: scope=1 closes all subassemblies, mode=1 unloads even if modified
        UF_CALL(UF_PART_close(partTag, 1, 1));
    }

    UF_CALL(UF_terminate());
    return 0;
}
