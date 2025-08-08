// File: CheckFileType.cpp
// VS2010 + NX8.5 C++ + UFUN
#include <iostream>
#include <string>

#include <uf.h>                       // UF_initialize / UF_terminate
#include <uf_assem.h>                 // UF_ASSEM_ask_root_part_occ
#include <NXOpen/Session.hxx>
#include <NXOpen/PartCollection.hxx>
#include <NXOpen/Part.hxx>
#include <NXOpen/PartLoadStatus.hxx>
#include <NXOpen/BasePart.hxx>
#include <NXOpen/PartCloseResponses.hxx>
#include <NXOpen/NXException.hxx>

using namespace NXOpen;

int main(int argc, char* argv[])
{
    // Simple command-line argument parsing
    std::string inputPath;
    for (int i = 1; i < argc; ++i)
    {
        if (std::string(argv[i]) == "-i" && i + 1 < argc)
        {
            inputPath = argv[i + 1];
            break;
        }
    }
    if (inputPath.empty())
    {
        std::cout << "Usage: " << argv[0] << " -i <full path to .prt file>\n";
        return 0;
    }

    // Initialize UFUN
    int err = UF_initialize();
    if (err)
    {
        std::cerr << "UF_initialize failed, error code: " << err << std::endl;
        return 1;
    }

    try
    {
        Session* ses = Session::GetSession();

        // Open the user-specified .prt file
        PartLoadStatus* loadStatus = nullptr;
        Part* part = ses->Parts()->OpenDisplay(
            inputPath.c_str(),
            &loadStatus);
        if (!part)
        {
            std::cerr << "Failed to open part: " << inputPath << std::endl;
            UF_terminate();
            return 1;
        }

        // Determine if it's an assembly or a model
        tag_t partTag = part->Tag();
        tag_t rootOcc = UF_ASSEM_ask_root_part_occ(partTag);
        bool isAsm = (rootOcc != NULL_TAG);

        std::cout << "File type: "
                  << (isAsm ? "Assembly" : "Model")
                  << std::endl;

        // Close the part
        part->Close(
            BasePart::CloseWholeTreeTrue,
            BasePart::CloseModifiedCloseModified,
            /*responses*/ nullptr);
    }
    catch (const NXException& ex)
    {
        std::cerr << "NXOpen exception: " << ex.Message() << std::endl;
    }

    // Terminate UFUN
    UF_terminate();
    return 0;
}
