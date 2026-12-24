// Les captures d'ecran de toutes les pages.
#include "Outils.h"

void screenshots (const juce::File& dir)
{
    ProteonProcessor proc;
    proc.lab.prepare (48000);
    std::unique_ptr<ProteonEditor> ed (dynamic_cast<ProteonEditor*> (proc.createEditor()));
    ed->setSize (1600, 900);
    auto& lab = proc.lab;
    auto& st = ed->root.st;
    auto shot = [&] (const String& n)
    {
        ed->root.refresh();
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
    listen (lab, 3.3f);
    st.tab = 0;
    shot ("1_recherche");
    lab.select (2);
    for (auto& m : lab.current()->chain)
        if (m.type == "rack")
            st.open.insert (m.id);
    lab.setLane ({ kMacroBlock, 0 }, { { 0, 0.1f }, { 0.3f, 0.7f }, { 0.6f, 0.4f }, { 1, 0.9f } });
    settle (lab);
    listen (lab, 2);
    st.tab = 1;
    shot ("2_construction");
    st.tab = 2;
    for (int t = 0; t < kTracks; ++t)
        if (lab.project.tracks[(size_t) t].c && lab.project.tracks[(size_t) t].c->role == "BASS")
            lab.select (t);
    shot ("3_sequence");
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
        lab.setDirect (false);
        settle (lab);
        listen (lab, 1);
        lab.keepVariant (2);
        shot ("3a_trig");
        st.hold (6);
        st.side = 1;
        shot ("3b_locks");
        st.held.clear();
        st.side = 2;
        shot ("3c_lfo");
        st.side = 3;
        shot ("3d_arp");
        st.side = 0;
        p.arp = {};
        lab.setPattern (p);
        lab.setDirect (false);
        for (int t = 0; t < kTracks; ++t)
            if (lab.project.tracks[(size_t) t].c && ! lab.project.tracks[(size_t) t].c->driven)
            {
                lab.select (t);
                st.side = 1;
                shot ("3e_tenu");
                break;
            }
        lab.varySteps (true, 0.5f);
        settle (lab);
        lab.launchRow (1);
        settle (lab);
        listen (lab, 3);
        shot ("3f_varier");
        st.side = 0;
    }
    st.tab = 3;
    shot ("4_macros");
    lab.setArrangement (true);
    st.gridArrange = true;
    settle (lab);
    listen (lab, 6);
    st.tab = 4;
    shot ("5_arrangement");
    lab.setMix (1,
        [] (Track& t)
        {
            t.gainDb = -3.5f;
            t.tone.lowCut = 180;
            t.tone.low = -4;
            t.pan = 0.15f;
        });
    lab.setMix (3, [] (Track& t) { t.gainDb = -11.2f; });
    st.mixing = true;
    listen (lab, 2);
    shot ("6_table");
}
