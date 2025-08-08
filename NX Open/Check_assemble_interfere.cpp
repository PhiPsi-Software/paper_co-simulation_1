#include <uf.h>
#include <uf_part.h>
#include <uf_obj.h>
#include <uf_modl.h>
#include <uf_assem.h>
#include <uf_assem_types.h>
#include <iostream>
#include <fstream>
#include <vector>
#include <cstring>
#include <string>

// Error checking macro
#define UF_CALL(X) ( report_error(__FILE__, __LINE__, #X, (X)) )

static int report_error(const char *file, int line, const char *call, int irc)
{
    if (irc)
    {
        std::cerr << "ERROR " << irc
                  << " at " << file << ":" << line
                  << " in call " << call << std::endl;
    }
    return irc;
}

// Structure to store each body and its associated occurrence
struct BodyItem
{
    tag_t body;
    tag_t occ;
};

int main(int argc, char* argv[])
{
    // 1. Parse command-line arguments
    char* inputPath = NULL;
    for (int i = 1; i < argc; ++i)
    {
        if ((strcmp(argv[i], "-i") == 0 || strcmp(argv[i], "/i") == 0)
            && i + 1 < argc)
        {
            inputPath = argv[i+1];
            break;
        }
    }
    if (inputPath == NULL)
    {
        std::cerr << "Model path not specified; use the -i parameter" << std::endl;
        return 1;
    }

    // Generate the output .txt file path
    std::string inPathStr(inputPath);
    std::string outPathStr = inPathStr;
    size_t lastDot = outPathStr.find_last_of('.');
    if (lastDot != std::string::npos)
        outPathStr.replace(lastDot, std::string::npos, ".txt");
    else
        outPathStr += ".txt";

    std::ofstream ofs(outPathStr.c_str());
    if (!ofs.is_open())
    {
        std::cerr << "Unable to create output file: " << outPathStr << std::endl;
        return 1;
    }

    // 2. Initialize UFUN
    if (UF_CALL(UF_initialize()) != 0)
        return 2;

    // 3. Open the assembly file
    tag_t workPartTag = NULL_TAG;
    UF_PART_load_status_t loadStatus;
    if (UF_CALL(UF_PART_open(inputPath, &workPartTag, &loadStatus)) != 0
        || workPartTag == NULL_TAG)
    {
        UF_terminate();
        std::cerr << "Failed to open model: " << inputPath << std::endl;
        return 3;
    }

    // 4. Get the root occurrence
    tag_t rootOcc = UF_ASSEM_ask_root_part_occ(workPartTag);

    // 5. Breadth-first collection of all child occurrences
    std::vector<tag_t> occs;
    occs.reserve(64);
    occs.push_back(rootOcc);
    for (int idx = 0; idx < (int)occs.size(); ++idx)
    {
        tag_t parent = occs[idx];
        tag_t* children = NULL;
        int nchild = UF_ASSEM_ask_all_part_occ_children(parent, &children);
        if (nchild > 0 && children != NULL)
        {
            for (int k = 0; k < nchild; ++k)
            {
                occs.push_back(children[k]);
            }
            UF_free(children);
        }
    }

    // 6. Iterate through each occurrence and collect visible bodies
    std::vector<BodyItem> bodies;
    bodies.reserve(occs.size() * 2);
    int occCount = (int)occs.size();
    for (int i = 0; i < occCount; ++i)
    {
        tag_t occ = occs[i];
        tag_t member = NULL_TAG;
        // Initial call to reset internal pointer
        UF_CALL(UF_ASSEM_cycle_objs_in_comp(occ, &member));
        while (member != NULL_TAG)
        {
            // Determine type and subtype
            int type, subtype;
            if (UF_CALL(UF_OBJ_ask_type_and_subtype(member, &type, &subtype)) != 0)
                break;
            if (type == UF_solid_type && subtype == 0)
            {
                // Check if hidden
                UF_OBJ_disp_props_s props;
                if (UF_CALL(UF_OBJ_ask_display_properties(member, &props)) == 0
                    && !props.blank_status)
                {
                    BodyItem item;
                    item.body = member;
                    item.occ  = occ;
                    bodies.push_back(item);
                }
            }
            // Move to next entity
            UF_CALL(UF_ASSEM_cycle_objs_in_comp(occ, &member));
        }
    }

    // 7. Check interference pairwise and record interfering pairs
    bool hasInterfere = false;
    int nb = (int)bodies.size();
    struct PairInfo { std::string nameA, nameB; };
    std::vector<PairInfo> interferencePairs;

    for (int i = 0; i < nb; ++i)
    {
        for (int j = i + 1; j < nb; ++j)
        {
            int results[1] = {0};
            if (UF_CALL(UF_MODL_check_interference(
                    bodies[i].body, 1,
                    &bodies[j].body, results)) != 0)
            {
                continue;
            }
            if (results[0] == 1)
            {
                hasInterfere = true;
                char nameBufA[256] = {0};
                char nameBufB[256] = {0};
                UF_OBJ_ask_name(bodies[i].occ, nameBufA);
                UF_OBJ_ask_name(bodies[j].occ, nameBufB);
                PairInfo pi;
                pi.nameA = nameBufA;
                pi.nameB = nameBufB;
                interferencePairs.push_back(pi);
            }
        }
    }

    // 8. Write results to TXT
    if (hasInterfere)
    {
        ofs << "Interferences detected" << std::endl;
        for (size_t k = 0; k < interferencePairs.size(); ++k)
        {
            PairInfo& p = interferencePairs[k];
            ofs << "Interference detected between component "
                << p.nameA << " and component " << p.nameB << std::endl;
        }
    }
    else
    {
        ofs << "No interferences detected" << std::endl;
    }
    ofs.close();

    // 9. Close and terminate session
    UF_PART_close(workPartTag, /*scope=*/1, /*mode=*/1);
    UF_terminate();
    return 0;
}
