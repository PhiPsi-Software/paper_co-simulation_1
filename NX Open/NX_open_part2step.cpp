// Required UF header files
#include <uf.h>
#include <uf_object_types.h>
#include <uf_part.h>

// Internal and external NXOpen header files
#include <NXOpen/Annotations.hxx>
#include <NXOpen/Assemblies_Component.hxx>
#include <NXOpen/Assemblies_ComponentAssembly.hxx>
#include <NXOpen/Body.hxx>
#include <NXOpen/BodyCollection.hxx>
#include <NXOpen/Face.hxx>
#include <NXOpen/Line.hxx>
#include <NXOpen/NXException.hxx>
#include <NXOpen/NXObject.hxx>
#include <NXOpen/Part.hxx>
#include <NXOpen/PartCollection.hxx>
#include <NXOpen/Session.hxx>
#include <NXOpen/Step214Creator.hxx>
#include <NXOpen/DexManager.hxx>

#include <iostream>
using namespace NXOpen;
using namespace std;

class MyClass
{
public:
    static Session* theSession;
    MyClass(char* inPart, char* outStep, char* defFile);
    ~MyClass();
    void do_it();

private:
    char* partName;
    char* stepFile;
    char* stepSettingsFile;
};

Session* MyClass::theSession = nullptr;

MyClass::MyClass(char* inPart, char* outStep, char* defFile)
  : partName(inPart)
  , stepFile(outStep)
  , stepSettingsFile(defFile)
{
    theSession = Session::GetSession();
}

MyClass::~MyClass()
{
}

void MyClass::do_it()
{
    cout << ">> Input .prt:    " << partName << endl;
    cout << ">> Output .step:  " << stepFile << endl;
    cout << ">> DEF file:      " << stepSettingsFile << endl;

    PartLoadStatus* loadStatus = nullptr;
    theSession->Parts()->OpenBaseDisplay(partName, &loadStatus);
    delete loadStatus;

    DexManager* dexMgr = theSession->DexManager();
    Step214Creator* creator = dexMgr->CreateStep214Creator();

    creator->SetInputFile(partName);
    creator->SetSettingsFile(stepSettingsFile);
    // Note: ReadSettingsFile() has been removed—SetSettingsFile() applies settings automatically

    creator->SetOutputFile(stepFile);

    // Export all object types
    creator->ObjectTypes()->SetCurves(true);
    creator->ObjectTypes()->SetSurfaces(true);
    creator->ObjectTypes()->SetSolids(true);
    creator->ObjectTypes()->SetProductData(true);
    creator->ObjectTypes()->SetCsys(true);
    creator->ObjectTypes()->SetPmiData(false);

    creator->SetFileSaveFlag(false);
    creator->SetLayerMask("1-256");
    creator->SetProcessHoldFlag(true);

    creator->Commit();
    creator->Destroy();

    theSession->Parts()->CloseAll(BasePart::CloseModifiedCloseModified, nullptr);
}

int main(int argc, char* argv[])
{
    if (argc != 4)
    {
        cerr << "Usage: ug_open_part2step.exe <input.prt> <output.step> <settings.def>" << endl;
        return 1;
    }

    try
    {
        MyClass app(argv[1], argv[2], argv[3]);
        app.do_it();
    }
    catch (const NXException& ex)
    {
        cerr << "NXException: " << ex.ErrorCode() << " - " << ex.Message() << endl;
        return 2;
    }
    catch (const exception& ex)
    {
        cerr << "STD Exception: " << ex.what() << endl;
        return 3;
    }
    catch (...)
    {
        cerr << "Unknown exception" << endl;
        return 4;
    }

    return 0;
}

// Called when unloading the library
extern "C" DllExport int ufusr_ask_unload()
{
    return (int)Session::LibraryUnloadOptionImmediately;
}
