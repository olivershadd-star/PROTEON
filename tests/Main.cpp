// Tests de PROTEON. Sans argument : tout ; "0" : sans les tirages ; "fuzz n" ; "images dossier" ; "empreinte dossier".
#include "Outils.h"

int failures = 0;

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc > 2 && String (argv[1]) == "images")
    {
        screenshots (juce::File (String (argv[2])));
        return 0;
    }
    if (argc > 2 && String (argv[1]) == "empreinte")
    {
        fingerprint (juce::File (String (argv[2])));
        return 0;
    }
    if (argc > 1 && String (argv[1]) == "fuzz")
    {
        fuzz (argc > 2 ? atoi (argv[2]) : 200);
        std::cout << (failures ? "ECHECS" : "TOUT EST BON") << std::endl;
        return failures ? 1 : 0;
    }
    if (argc > 1 && (String (argv[1]) == "souris" || String (argv[1]) == "table" || String (argv[1]) == "mouvement"))
    {
        if (String (argv[1]) == "souris")
        {
            testMouse();
            testModuleMenu();
        }
        else if (String (argv[1]) == "table")
            testConsole();
        else
            testMotion();
        std::cout << (failures ? "ECHECS" : "TOUT EST BON") << std::endl;
        return failures ? 1 : 0;
    }
    const int seeds = argc > 1 ? atoi (argv[1]) : 1;
    testCatalog();
    testConsole();
    testMotion();
    testSequence();
    testKinetakt();
    testNeighbour();
    testLocks();
    testSave();
    testDirt();
    testVary (std::max (1, seeds));
    testLab();
    testMouse();
    testModuleMenu();
    if (seeds > 0)
        testDraws (seeds);
    std::cout << (failures ? "ECHECS : " + std::to_string (failures) : std::string ("TOUT EST BON")) << std::endl;
    return failures ? 1 : 0;
}
