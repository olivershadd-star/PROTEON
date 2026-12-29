// Les captures d'ecran de toutes les vues.
#include "Outils.h"

namespace
{
using ui::View;

// un motif qui montre tout ce que sait faire KINETAKT
void showPattern (Lab& lab, ui::State& st)
{
    auto p = lab.current()->patterns[0];
    p.length = 16;
    p.speed = 1;
    for (int i : { 0, 4, 6, 10, 12 })
    {
        auto& s = p.steps[(size_t) i];
        s.on = true;
        s.note = 36 + (i == 6 ? 3 : (i == 10 ? 1 : 0));
        s.len = 1;
    }
    p.steps[6].cond = conditionNames().indexOf ("1:4");
    p.steps[6].retrig = 3;
    p.steps[10].prob = 75;
    p.steps[12].cond = condNotFill;
    std::vector<Target> ts;
    for (auto& c : lockChoices (*lab.current(), 0))
        ts.push_back (c.t);
    for (int i : { 0, 4, 6, 8, 10, 12 })
        p.steps[(size_t) i].setLock (ts[0], 0.2f + 0.05f * (float) i);
    for (size_t k = 1; k < 4 && k < ts.size(); ++k)
        p.steps[6].setLock (ts[k], 0.3f * (float) k);
    p.lfo = { 0, 6, 0, 45, ts[1] };
    p.arp = { 3, 1, 2, 60, true, { 3, 7, 12 } };
    lab.setPattern (p);
    st.lockParam = ts[0];
    st.step = 6;
}
} // namespace

void screenshots (const juce::File& dir)
{
    ProteonProcessor proc;
    proc.lab.prepare (48000);
    std::unique_ptr<ProteonEditor> ed (dynamic_cast<ProteonEditor*> (proc.createEditor()));
    ed->setSize (1880, 960);
    auto& lab = proc.lab;
    auto& st = ed->root.st;
    auto shot = [&] (const String& n)
    {
        ed->root.refresh();
        for (int i = 0; i < 6; ++i)
            ed->root.tickAll();
        const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        juce::FileOutputStream os (dir.getChildFile (n + ".png"));
        os.setPosition (0);
        os.truncate();
        juce::PNGImageFormat().writeImageToStream (img, os);
    };
    shot ("0_depart");
    lab.draw.styleId = "INDUS_TECHNO";
    lab.hybrid = { 0.8f, 0.6f, 0.4f };
    lab.random();
    settle (lab);
    for (int t = 0; t < kTracks; ++t)
        if (const auto& c = lab.project.tracks[(size_t) t].c; c && c->driven)
            lab.select (t);
    lab.setMacro (1, "", [] (Macro& m) { m.move = Move::Lfo; });
    lab.setMacro (2, "",
        [] (Macro& m)
        {
            m.move = Move::Drawing;
            m.drawing.wave (0, 2);
            m.drawing.setBars (4);
            m.drawing.shape = Drawing::Steps;
        });
    settle (lab);
    listen (lab, 3.3f);
    shot ("1_rack");
    st.firstRow = st.lastRow();
    shot ("1b_rack_fin");
    st.firstRow = 0;
    if (! lab.current()->chain.empty())
        st.showModule (lab.current()->chain[0].id);
    shot ("1c_module");
    st.showSource();
    shot ("1d_source");
    st.showA (ui::paWave);
    st.showB (ui::pbMix);
    shot ("1e_son_mix");
    st.showA (ui::paLibrary);
    st.showB (ui::pbShape);
    st.pageM = 1;
    shot ("1f_bibliotheque");
    st.showA (ui::paProjects);
    st.showB (ui::pbLife);
    st.pageM = 2;
    shot ("1g_projets");
    st.showB (ui::pbFreeze);
    st.pageM = 3;
    shot ("1h_figer");
    st.showB (ui::pbPitch);
    st.pageM = 0;
    st.showA (ui::paZcr);
    shot ("1i_hauteur");
    st.showA (ui::paDraw);
    st.showB (ui::pbSheet);
    st.choose (0, -1);
    shot ("2_modules");
    st.choosing = false;
    st.show (View::Kinetakt);
    showPattern (lab, st);
    lab.setDirect (false);
    settle (lab);
    listen (lab, 1);
    lab.keepVariant (2);
    shot ("3_kinetakt");
    st.hold (6);
    shot ("3b_tenu");
    st.held.clear();
    st.side = 1;
    shot ("3c_arp");
    st.side = 2;
    shot ("3d_seq");
    st.side = 0;
    st.drawMacro = 2;
    st.show (View::Draw);
    shot ("4_dessin");
    st.drawMacro = 1;
    shot ("4b_lfo");
    st.drawMacro = 8;
    st.lane = { kMacroBlock, 0 };
    lab.setLane (st.lane, { { 0, 0.1f }, { 0.3f, 0.7f }, { 0.6f, 0.4f }, { 1, 0.9f } });
    shot ("4c_reglage");
    lab.setArrangement (true);
    settle (lab);
    listen (lab, 6);
    st.show (View::Song);
    shot ("5_morceau");
    lab.setMix (1,
        [] (Track& t)
        {
            t.gainDb = -3.5f;
            t.tone.lowCut = 180;
            t.tone.low = -4;
            t.pan = 0.15f;
            t.sendA = 0.4f;
        });
    lab.setMix (3, [] (Track& t) { t.gainDb = -11.2f; });
    lab.setMasterSettings (
        [] (Project& p)
        {
            p.glue = 0.4f;
            p.masterTone.low = 2;
        });
    st.showMixer (true);
    listen (lab, 2);
    shot ("6_mixage");
}
