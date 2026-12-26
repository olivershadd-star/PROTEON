// La page SEQUENCE a la souris : chaque geste doit faire ce que dit le mode d'emploi.
#include "Outils.h"
#include "../src/ui/BlockBox.h"

namespace
{
struct Mouse
{
    juce::Component& screen;
    juce::Component* under = nullptr;
    juce::Point<int> from;

    juce::MouseEvent event (juce::Point<int> at, bool right, bool dragged) const
    {
        const auto button = right ? juce::ModifierKeys::rightButtonModifier : juce::ModifierKeys::leftButtonModifier;
        const auto now = juce::Time::getCurrentTime();
        auto local = [this] (juce::Point<int> p) { return under->getLocalPoint (&screen, p).toFloat(); };
        return { juce::Desktop::getInstance().getMainMouseSource(), local (at), button, 1, 0, 0, 0, 0, under, under,
            now, local (from), now, 1, dragged };
    }

    void down (int x, int y, bool right = false)
    {
        from = { x, y };
        under = screen.getComponentAt (from);
        under->mouseDown (event (from, right, false));
    }

    void drag (int x, int y, bool right = false) const { under->mouseDrag (event ({ x, y }, right, true)); }

    void up (int x, int y, bool right = false) const { under->mouseUp (event ({ x, y }, right, true)); }

    void click (int x, int y, bool right = false)
    {
        down (x, y, right);
        under->mouseUp (event (from, right, false));
    }

    void wheel (int x, int y, float dy)
    {
        from = { x, y };
        under = screen.getComponentAt (from);
        juce::MouseWheelDetails w {};
        w.deltaY = dy;
        under->mouseWheelMove (event (from, false, false), w);
    }
};

// reperes du plan 1600 x 900
int stepX (int step)
{
    return 248 + step * 49 + 24;
}

constexpr int keyY = 826, velBottom = 744, lockTop = 752, lockBottom = 792, gridTop = 604;
} // namespace

void testMouse()
{
    ProteonProcessor proc;
    proc.lab.prepare (48000);
    std::unique_ptr<ProteonEditor> ed (dynamic_cast<ProteonEditor*> (proc.createEditor()));
    ed->setSize (1600, 900);
    ed->setVisible (true);
    auto& lab = proc.lab;
    auto& st = ed->root.st;
    lab.draw.styleId = "INDUS_TECHNO";
    lab.random();
    for (int t = 0; t < kTracks; ++t)
        if (const auto& c = lab.project.tracks[(size_t) t].c; c && c->driven)
            lab.select (t);
    Pattern clean;
    clean.steps[0].on = true;
    clean.steps[0].note = 50;
    lab.setPattern (clean);
    st.tab = 2;
    st.side = 1;
    ed->root.refresh();
    Mouse mouse { *ed };
    auto pattern = [&]() -> const Pattern& { return lab.current()->patterns[(size_t) lab.variant()]; };
    auto step = [&] (int i) -> const Step& { return pattern().steps[(size_t) i]; };

    // les touches de pas
    mouse.click (stepX (4), keyY);
    CHECK (step (4).on && step (4).note == 50 && st.step == 4, "clic sur une touche : le pas s'allume");
    mouse.click (stepX (4), keyY);
    CHECK (! step (4).on, "reclic : le pas s'eteint");
    lab.undo();
    CHECK (step (4).on, "annuler rend le pas");
    st.refresh();

    // la grille : poser, allonger, retirer
    mouse.down (stepX (8), gridTop + 50);
    const int note = step (8).note;
    CHECK (step (8).on, "clic dans la grille : une note");
    mouse.drag (stepX (10), gridTop + 50);
    mouse.up (stepX (10), gridTop + 50);
    CHECK (step (8).len == 3 && step (8).note == note, "tirer a droite : la note dure " << step (8).len);
    mouse.click (stepX (8), gridTop + 50);
    CHECK (! step (8).on, "clic sur la note : elle s'en va");

    // les velocites
    mouse.down (stepX (0), velBottom - 2);
    mouse.drag (stepX (0), velBottom - 15);
    mouse.up (stepX (0), velBottom - 15);
    CHECK (std::abs (step (0).vel - 63) < 5, "velocite " << step (0).vel);

    // la ligne LOCK : dessiner, molette, gommer
    st.lockParam = lockChoices (*lab.current(), 0).at (0).t;
    st.refresh();
    mouse.down (stepX (0), lockTop + 2);
    mouse.drag (stepX (1), lockBottom - 2);
    mouse.up (stepX (1), lockBottom - 2);
    CHECK (step (0).locks == 1 && step (1).locks == 1, "ligne LOCK : deux pas verrouilles");
    CHECK (step (0).lock[0].v > step (1).lock[0].v, "ligne LOCK : hauteurs");
    mouse.wheel (stepX (5), lockTop + 10, 1);
    CHECK (step (5).locks == 1, "molette sur un pas : un lock");
    mouse.down (stepX (1), lockTop + 10, true);
    mouse.up (stepX (1), lockTop + 10, true);
    CHECK (step (1).locks == 0, "clic droit sur la ligne LOCK : gomme");

    // tenir un pas, et la croix de la liste des locks
    mouse.click (stepX (0), keyY, true);
    CHECK (st.held.count (0) == 1, "clic droit sur une touche : le pas est tenu");
    mouse.click (1338, 658);
    CHECK (step (0).locks == 0, "la croix enleve le lock");
    mouse.click (stepX (0), keyY, true);
    CHECK (st.held.empty(), "deuxieme clic droit : le pas est lache");

    // les variantes
    mouse.click (77, 620);
    CHECK (lab.variant() == 1, "bouton B");

    // la table de mixage : ouvrir, tirer un volume, finesse, remise a zero, fermer
    mouse.click (586, 78);
    CHECK (st.mixing, "la table s'ouvre");
    int t = 0;
    while (! lab.project.tracks[(size_t) t].c)
        ++t;
    const auto& track = lab.project.tracks[(size_t) t];
    const int x = 12 + t * 76 + 35, y = 600;
    mouse.down (x, y);
    CHECK (track.gainDb == 0, "cliquer un volume ne le fait pas sauter");
    mouse.drag (x, y + 60);
    mouse.up (x, y + 60);
    CHECK (track.gainDb < -4 && track.gainDb > -8, "volume tire de 60 points : " << track.gainDb);
    mouse.wheel (x, y, 1);
    lab.undo();
    CHECK (std::abs (lab.project.tracks[(size_t) t].gainDb) < 0.01, "annuler rend le volume");
    lab.setMix (t, [] (Track& q) { q.gainDb = -9; });
    lab.levelAll();
    CHECK (lab.project.tracks[(size_t) t].gainDb == 0, "remise a plat");
    mouse.click (1500, 79);
    CHECK (! st.mixing, "la table se ferme");
}

// Le menu d'un module reste valable quand la chaine est redessinee pendant qu'il est ouvert (plantage de la 0.3.0)
void testModuleMenu()
{
    ProteonProcessor proc;
    proc.lab.prepare (48000);
    std::unique_ptr<ProteonEditor> ed (dynamic_cast<ProteonEditor*> (proc.createEditor()));
    ed->setSize (1600, 900);
    auto& lab = proc.lab;
    auto& st = ed->root.st;
    lab.draw.styleId = "INDUS_TECHNO";
    lab.random();
    for (int t = 0; t < kTracks; ++t)
        if (lab.project.tracks[(size_t) t].c)
            lab.select (t);
    lab.current()->chain.clear();
    lab.addModule ("modular.filter");
    lab.addModule ("modular.comb");
    st.tab = 1;
    ed->root.refresh();
    const int id = lab.current()->chain[0].id;

    std::function<ui::BlockBox*(juce::Component&)> find = [&] (juce::Component& c) -> ui::BlockBox*
    {
        if (auto* b = dynamic_cast<ui::BlockBox*> (&c); b && b->b.id == id)
            return b;
        for (auto* k : c.getChildren())
            if (auto* b = find (*k))
                return b;
        return nullptr;
    };
    auto* box = find (*ed);
    CHECK (box != nullptr, "le module n'est pas a l'ecran");
    if (! box)
        return;
    const auto choice = box->choice();
    const juce::Component::SafePointer<juce::Component> old (box);
    ed->root.refresh();
    CHECK (old == nullptr, "la chaine n'a pas ete redessinee");
    choice (0);
    choice (3);
    CHECK (lab.current()->chain[1].id == id, "deplacer a droite");
    choice (2);
    CHECK (lab.current()->chain[0].id == id, "deplacer a gauche");
    choice (4);
    CHECK (lab.current()->chain.size() == 1, "retirer");
    choice (3); // le module n'existe plus : rien ne se passe
}
