#include <uf.h>
#include <uf_part.h>
#include <uf_assem.h>
#include <uf_obj.h>
#include <iostream>
#include <fstream>
#include <vector>
#include <set>
#include <string>
#include <cstring>

// Error checking macro
#define UF_CALL(X) ( report_error(__FILE__, __LINE__, #X, (X)) )

static int report_error(const char *file, int line, const char *call, int irc)
{
    if (irc)
        std::cerr << "ERROR " << irc
                  << " at " << file << ":" << line
                  << " in call " << call << std::endl;
    return irc;
}

// Recursively traverse occurrences and insert names into the set
void collect_occ_names(tag_t occ, std::set<std::string> &names)
{
    char nameBuf[256] = {0};
    if (UF_CALL(UF_OBJ_ask_name(occ, nameBuf)) == 0)
        names.insert(std::string(nameBuf));

    tag_t* children = nullptr;
    int nchild = UF_ASSEM_ask_all_part_occ_children(occ, &children);
    for (int i = 0; i < nchild; ++i)
        collect_occ_names(children[i], names);
    if (children) UF_free(children);
}

int main(int argc, char* argv[])
{
    const char* inputPath = nullptr;
    const char* outputPath = nullptr;

    // Parse command-line arguments
    for (int i = 1; i < argc; ++i)
    {
        if ((strcmp(argv[i], "-i") == 0 || strcmp(argv[i], "/i") == 0) && i + 1 < argc)
        {
            inputPath = argv[++i];
        }
        else if ((strcmp(argv[i], "-o") == 0 || strcmp(argv[i], "/o") == 0) && i + 1 < argc)
        {
            outputPath = argv[++i];
        }
    }

    if (!inputPath || !outputPath)
    {
        std::cerr << "Usage: get_part.exe -i <assembly full path> -o <output file.txt>" << std::endl;
        return 1;
    }

    // Initialize UFUN
    if (UF_CALL(UF_initialize()) != 0) return 1;

    // Open the assembly
    tag_t partTag = NULL_TAG;
    UF_PART_load_status_t status;
    if (UF_CALL(UF_PART_open(inputPath, &partTag, &status)) != 0
     || partTag == NULL_TAG)
    {
        std::cerr << "Failed to open: " << inputPath << std::endl;
        UF_terminate();
        return 1;
    }

    // Collect all occurrence names (automatically de-duplicated)
    tag_t rootOcc = UF_ASSEM_ask_root_part_occ(partTag);
    std::set<std::string> uniqueNames;
    collect_occ_names(rootOcc, uniqueNames);

    // Write to output file
    std::ofstream ofs(outputPath);
    if (!ofs.is_open())
    {
        std::cerr << "Unable to create output file: " << outputPath << std::endl;
        UF_CALL(UF_PART_close(partTag, /*scope=*/1, /*mode=*/1));
        UF_terminate();
        return 1;
    }
    for (const auto &name : uniqueNames)
    {
        ofs << name << std::endl;
    }
    ofs.close();

    // Close and terminate
    UF_CALL(UF_PART_close(partTag, /*scope=*/1, /*mode=*/1));
    UF_terminate();
    return 0;
}
