// PROTEON - ANKS Labs
// La page SEQUENCE : elle place ses trois panneaux et les rafraichit quand le motif change.
#include "SeqModel.h"

namespace proteon::ui
{
struct Seq final : Page
{
    SeqModel model { st };
    std::unique_ptr<Page> vary { makeVaryPanel (model) }, steps { makeStepPanel (model) },
        side { makeSidePanel (model) };
    juce::uint64 seen = 0; // version du motif deja affichee

    explicit Seq (State& s) : Page (s)
    {
        model.rebuild = [this] { rebuild(); };
        for (auto* p : { vary.get(), steps.get(), side.get() })
            addAndMakeVisible (p);
    }

    void resized() override
    {
        vary->setBounds (0, 0, 180, getHeight());
        // les noms de la ligne LOCK commencent sous le bord du panneau de gauche
        steps->setBounds (172, 0, 938, getHeight());
        side->setBounds (1116, 0, getWidth() - 1116, getHeight());
    }

    void rebuild() override
    {
        auto* p = model.pat();
        seen = p ? lab.track().patternRevision[(size_t) lab.variant()] : 0;
        if (p)
            model.tidy (*p);
        for (auto* x : { vary.get(), steps.get(), side.get() })
            x->rebuild();
    }

    void tick() override
    {
        const bool changed = model.pat() && seen != lab.track().patternRevision[(size_t) lab.variant()];
        if (changed && ! juce::ModifierKeys::getCurrentModifiersRealtime().isRightButtonDown())
            rebuild();
        steps->tick();
        side->tick();
    }
};

std::unique_ptr<Page> makeSequence (State& s)
{
    return std::make_unique<Seq> (s);
}
} // namespace proteon::ui
