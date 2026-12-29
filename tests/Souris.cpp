// L'ecran a la souris : chaque geste doit faire ce que dit le mode d'emploi.
#include "Outils.h"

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

// reperes du plan 1880 x 960 : la vue centrale commence en (400, 348)
int stepX (int step)
{
    return 413 + (int) (65.875 * step) + 30;
}

constexpr int keyY = 911, noteY = 470, velBottom = 592, velTop = 545, lockTop = 604, lockBottom = 648;

struct Stage // un programme ouvert, avec un morceau tire et une piste a notes choisie
{
    ProteonProcessor proc;
    std::unique_ptr<ProteonEditor> ed;
    Lab& lab { proc.lab };

    Stage()
    {
        lab.prepare (48000);
        ed.reset (dynamic_cast<ProteonEditor*> (proc.createEditor()));
        ed->setSize (1880, 960);
        ed->setVisible (true);
        lab.draw.styleId = "INDUS_TECHNO";
        lab.random();
        for (int t = 0; t < kTracks; ++t)
            if (const auto& c = lab.project.tracks[(size_t) t].c; c && c->driven)
                lab.select (t);
    }

    ui::State& st() const { return ed->root.st; }
};

void testKinetaktMouse()
{
    Stage s;
    auto& lab = s.lab;
    auto& st = s.st();
    Pattern clean;
    clean.steps[0].on = true;
    clean.steps[0].note = 50;
    lab.setPattern (clean);
    st.show (ui::View::Kinetakt);
    Mouse mouse { *s.ed };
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
    mouse.down (stepX (8), noteY);
    const int note = step (8).note;
    CHECK (step (8).on, "clic dans la grille : une note");
    mouse.drag (stepX (10), noteY);
    mouse.up (stepX (10), noteY);
    CHECK (step (8).len == 3 && step (8).note == note, "tirer a droite : la note dure " << step (8).len);
    mouse.click (stepX (8), noteY);
    CHECK (! step (8).on, "clic sur la note : elle s'en va");

    // les velocites
    mouse.down (stepX (0), velBottom - 2);
    mouse.drag (stepX (0), (velBottom + velTop) / 2);
    mouse.up (stepX (0), (velBottom + velTop) / 2);
    CHECK (std::abs (step (0).vel - 63) < 9, "velocite " << step (0).vel);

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
    mouse.click (1181, 719);
    CHECK (step (0).locks == 0, "la croix enleve le lock");
    mouse.click (stepX (0), keyY, true);
    CHECK (st.held.empty(), "deuxieme clic droit : le pas est lache");

    // les variantes
    mouse.click (525, 371);
    CHECK (lab.variant() == 1, "bouton B");
}

void testRackMouse()
{
    Stage s;
    auto& lab = s.lab;
    auto& st = s.st();
    lab.current()->chain.clear();
    for (auto* m : { "modular.filter", "modular.comb", "rx.CHORUS" })
        lab.addModule (m);
    st.show (ui::View::Rack);
    Mouse mouse { *s.ed };
    auto id = [&] (int i) { return lab.current()->chain[(size_t) i].id; };
    const int a = id (0), b = id (1), c = id (2);

    // prendre le premier module par son bandeau et le poser sur le troisieme
    mouse.down (690, 366);
    mouse.drag (720, 400);
    mouse.drag (700, 590);
    mouse.up (700, 590);
    CHECK (id (0) == b && id (1) == c && id (2) == a, "glisser un module sur la troisieme place");
    mouse.down (690, 530);
    mouse.drag (690, 400);
    mouse.up (690, 400);
    CHECK (id (0) == a && id (1) == b && id (2) == c, "le ramener a la premiere");

    // emplacement libre, liste des modules, double-clic
    mouse.click (1066, 604);
    CHECK (st.choosing && st.chooseFilter == 1, "le bouton d'un emplacement libre ouvre la liste");
    mouse.click (1450, 371);
    st.refresh();
    CHECK (! st.choosing && lab.current()->chain.size() == 3, "la croix referme la liste");

    // un potard : la molette le tourne, le son suit
    const auto before = lab.current()->chain[0].p;
    mouse.wheel (442, 452, -1);
    CHECK (lab.current()->chain[0].p != before,
        "la molette tourne un potard du rack : " << typeid (*mouse.under).name() << " " << st.touched.block);

    // le potard TIRER refait un morceau
    const auto seed = lab.draw.seed;
    mouse.click (940, 133);
    CHECK (lab.draw.seed != seed, "TIRER");
}

void testOtherViews()
{
    Stage s;
    auto& lab = s.lab;
    auto& st = s.st();
    Mouse mouse { *s.ed };

    // DESSIN : tracer le mouvement du macro 1, puis l'effacer depuis sa carte
    st.drawMacro = 0;
    st.show (ui::View::Draw);
    mouse.down (420, 780);
    mouse.drag (1000, 500);
    mouse.drag (1460, 780);
    mouse.up (1460, 780);
    const auto& m = lab.current()->macros[0];
    CHECK (m.move == Move::Drawing && m.drawing.at (0.55) > 0.7f && m.drawing.at (0.02) < 0.2f, "tracer un dessin");
    mouse.click (1630, 309);
    CHECK (lab.current()->macros[0].move == Move::Hand, "Effacer rend la main");

    // MORCEAU : peindre C sur la piste choisie
    st.brush = 2;
    st.show (ui::View::Song);
    const int t = lab.selected, y = 348 + 66 + t * 25 + 12;
    mouse.down (520, y);
    mouse.drag (640, y);
    mouse.up (640, y);
    const int k = lab.project.blockAt (t, 2);
    CHECK (k >= 0 && lab.project.tracks[(size_t) t].blocks[(size_t) k].slot == 2, "peindre un bloc C");
    lab.undo();

    // un ecran : la page Melange, et sa ligne Reverbe a la molette
    mouse.click (1162, 59);
    CHECK (st.pageB == ui::pbMix, "onglet Melange");
    const float send = lab.track().sendA;
    mouse.wheel (1200, 138, send > 0.9f ? -1 : 1);
    CHECK (lab.track().sendA != send, "molette sur une ligne de l'ecran " << send);

    // la table de mixage : ouvrir, tirer un volume, finesse, remise a plat, fermer
    mouse.click (1826, 28);
    CHECK (st.mixing, "la table s'ouvre");
    int n = 0;
    while (! lab.project.tracks[(size_t) n].c)
        ++n;
    const auto& track = lab.project.tracks[(size_t) n];
    const int x = 10 + n * 92 + 30, fy = 660;
    mouse.down (x, fy);
    CHECK (track.gainDb == 0, "cliquer un volume ne le fait pas sauter");
    mouse.drag (x, fy + 40);
    mouse.up (x, fy + 40);
    CHECK (track.gainDb < -4 && track.gainDb > -14, "volume tire de 40 points : " << track.gainDb);
    mouse.wheel (x, fy, 1);
    lab.undo();
    CHECK (std::abs (lab.project.tracks[(size_t) n].gainDb) < 0.01, "annuler rend le volume");
    lab.setMix (n, [] (Track& q) { q.gainDb = -9; });
    lab.levelAll();
    CHECK (lab.project.tracks[(size_t) n].gainDb == 0, "remise a plat");
    mouse.click (100, 28);
    mouse.click (1826, 28);
    CHECK (! st.mixing, "la table se ferme");
}
} // namespace

void testMouse()
{
    testKinetaktMouse();
    testRackMouse();
    testOtherViews();
    std::cout << "Souris : pas, grille, rack, dessin, morceau, ecrans, table verifies" << std::endl;
}

// Le menu d'un module reste valable quand la chaine est redessinee pendant qu'il est ouvert (plantage de la 0.3.0)
void testModuleMenu()
{
    Stage s;
    auto& lab = s.lab;
    auto& st = s.st();
    lab.current()->chain.clear();
    lab.addModule ("modular.filter");
    lab.addModule ("modular.comb");
    st.show (ui::View::Rack);
    const int id = lab.current()->chain[0].id;
    const auto choice = ui::moduleMenu (st, id, 0);
    lab.removeTrack (0);
    st.refresh();
    choice (0);
    choice (4);
    CHECK (lab.current()->chain[1].id == id, "deplacer a droite");
    choice (3);
    CHECK (lab.current()->chain[0].id == id, "deplacer a gauche");
    choice (5);
    CHECK (lab.current()->chain.size() == 1, "retirer");
    choice (4); // le module n'existe plus : rien ne se passe
    choice (1);
    st.refresh();
    choice (2);
    st.refresh();
    CHECK (! st.choosing, "la liste des modules vise un module disparu");
}
