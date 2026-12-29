// PROTEON - ANKS Labs
// Un ecran ambre : des lignes « nom ... valeur » qu'on regle a la molette, en glissant ou avec les boutons.
#pragma once
#include "Editor.h"

namespace proteon::ui
{
struct Row
{
    enum Kind
    {
        Text,
        Param,
        Action,
        Head, // titre d'un groupe
        Gap
    };

    Kind kind = Text;
    String name, value;
    juce::Colour colour; // transparent : ambre
    bool marked = false; // la ligne en service (son choisi, dossier ouvert...)
    ParamInfo info;
    float v = 0;
    Target target; // un reglage du son : clic droit = macro, automation...
    std::function<void()> start;
    std::function<void (float)> change;
    std::function<void()> act;     // clic
    std::function<void()> confirm; // OK ou double-clic, quand il fait autre chose que le clic
    std::function<void()> right;

    bool usable() const { return kind == Param || kind == Action; }

    float height() const { return kind == Gap ? 6.0f : 18.0f; }
};

using Rows = std::vector<Row>;

struct ScreenPage
{
    String titleA, titleB;
    Rows a, b;
    bool lists = false; // la molette fait defiler au lieu de regler
};

// ---- fabriques de lignes
Row textRow (const String& name, const String& value, juce::Colour = {});
Row headRow (const String&);
void addNote (std::vector<Row>&, const String&); // une phrase, sur autant de lignes qu'il faut
Row gapRow();
Row actionRow (const String& name, const String& value, std::function<void()>);
Row paramRow (const ParamInfo&, float v, std::function<void()> start, std::function<void (float)> change);
Row soundRow (State&, const BlockView&, int param, const String& name = {}); // un reglage de la construction
ParamInfo range (
    const char* name, float lo, float hi, float def, const char* unit = "", float skew = 1, float step = 0);
ParamInfo choice (const char* name, juce::StringArray);
ParamInfo yesNo (const char* name);

// ---- les pages
juce::StringArray pagesOfA(), pagesOfB(), pagesOfMaster();
ScreenPage pageA (State&, int page);
Rows pageB (State&, int page, String& title);
Rows pageMaster (State&, int page);
ScreenPage libraryPage (State&);
ScreenPage projectsPage (State&);
} // namespace proteon::ui
