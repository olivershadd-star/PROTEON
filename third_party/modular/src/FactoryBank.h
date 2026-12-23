#pragma once
#include "Engine.h"
#include <string>
#include <utility>
namespace anks::factory {
struct Setting {
    std::string id;
    double value;
};
struct Gesture {
    int module;
    std::string field;
    double low, high;
};
struct Patch {
    std::string name, family, description;
    int low = 36, high = 84;
    Parameters sound;
    std::vector<Setting> values;
    std::vector<Gesture> gestures;
    Patch(const char* n, const char* f, const char* d, int lo, int hi)
        : name(n), family(f), description(d), low(lo), high(hi) {
        sound.morphSource = true;
        sound.polyphony = 8;
        sound.rack.enabled = true;
        sound.rack.customChain = true;
        for (size_t i = 0; i < rackSlotCount; ++i) {
            sound.rack.chain[i] = int(i);
            sound.rack.modules[i].type = Module::Empty;
            sound.rack.modules[i].modernDsp = true;
            sound.rack.modules[i].grainMode = 1;
            module(int(i), Module::Empty, .8);
        }
        c(osc_layout, 1);
        c(oa_level, -9);
        c(ob_level, -60);
        c(noise_level, -60);
        c(sub_level, -60);
        c(env_decay, .4);
        c(env_sustain, .7);
        osc(0, OscType::Analogique);
        osc(1, OscType::Analogique);
        global("source_mode", 1);
        global("rack_on", 1);
        global("wave_level", -60);
        global("polyphony", 8);
        envelope(.008, .35, -8);
    }
    void global(const char* id, double value) { values.push_back({id, value}); }
    void c(ChassisField field, double value) {
        sound.chassis[field] = value;
        global(chassisFields[field].id, value);
    }
    void envelope(double attack, double release, double db) {
        sound.attack = attack;
        sound.release = release;
        sound.outputDb = db;
        global("attack", attack);
        global("release", release);
        global("output", db);
    }
    std::string pre(int slot) const { return "m" + std::to_string(slot + 1) + "_"; }
    void osc(int slot, OscType type) {
        sound.setOscType(slot, type);
        c(slot == 0 ? oa_type : ob_type, double(int(type)));
        for (int k = 0; k < oscKnobCount; ++k)
            o(slot, k, sound.oscKnobs[size_t(slot)][size_t(k)]);
    }
    void o(int slot, int knob, double value) {
        sound.oscKnobs[size_t(slot)][size_t(knob)] = value;
        const auto type = oscTypeOf(sound.chassis[slot == 0 ? oa_type : ob_type]);
        std::string id = slot == 0 ? "oa_" : "ob_";
        id += oscInfo(type).key;
        id += knob < 9 ? "_0" : "_";
        values.push_back({id + std::to_string(knob + 1), value});
    }
    void module(int slot, int type, double mix) {
        sound.rack.modules[size_t(slot)].type = type;
        r(slot, "mix", &RackParameters::mix, mix);
        global((pre(slot) + "type").c_str(), type < Module::Fm ? type : Module::Empty);
        global((pre(slot) + "kind").c_str(), -1);
        global((pre(slot) + "surge_kind").c_str(), -1);
        global((pre(slot) + "fx_kind").c_str(), -1);
        const bool light = type >= Module::LowPassGate && type <= Module::EnvelopeFollower;
        global((pre(slot) + "light_kind").c_str(), light ? type : -1);
        global((pre(slot) + "life_kind").c_str(), isLife(type) ? type : -1);
    }
    template <class T> void r(int slot, const char* id, T RackParameters::* member, double value) {
        sound.rack.modules[size_t(slot)].*member = T(value);
        values.push_back({pre(slot) + id, value});
    }
    void light(int slot, LightField field, double value) {
        sound.rack.modules[size_t(slot)].light[field] = value;
        values.push_back({pre(slot) + lightFields[size_t(field)].id, value});
    }
    void body(int slot, double decay, double brightness, double mix) {
        module(slot, Module::Resonator, mix);
        auto& bodies = sound.rack.modules[size_t(slot)].body;
        for (int b = 0; b < 2; ++b) {
            bodies[size_t(b)].decay = decay * (b ? 1.18 : 1);
            bodies[size_t(b)].brightness = brightness;
            bodies[size_t(b)].detune = b ? 3 : 0;
            const auto prefix = pre(slot) + (b ? "b2_" : "b1_");
            values.push_back({prefix + "decay", bodies[size_t(b)].decay});
            values.push_back({prefix + "brightness", brightness});
            values.push_back({prefix + "detune", bodies[size_t(b)].detune});
        }
    }
    void filter(int slot, double hz, double q = .707, int mode = 0) {
        module(slot, Module::Filter, 1);
        r(slot, "cutoff", &RackParameters::cutoff, hz);
        r(slot, "q", &RackParameters::q, q);
        r(slot, "filter_mode", &RackParameters::filterMode, mode);
    }
    void grain(int slot, double mix, double size, double density, int mode = 2) {
        module(slot, Module::Granular, mix);
        r(slot, "grain_size", &RackParameters::grainSize, size);
        r(slot, "density", &RackParameters::density, density);
        r(slot, "grain_mode", &RackParameters::grainMode, mode);
        r(slot, "position", &RackParameters::position, .18);
        r(slot, "scatter", &RackParameters::scatter, .12);
    }
    void lpg(int slot, double decay, bool held = false) {
        module(slot, Module::LowPassGate, .75);
        light(slot, lg_decay, decay);
        light(slot, lg_mode, held ? 1 : 0);
        light(slot, lg_tone, 7000);
    }
    void saturation(int slot, double drive, double mix) {
        module(slot, Module::Saturation, mix);
        r(slot, "drive", &RackParameters::drive, drive);
        r(slot, "tone", &RackParameters::tone, 6500);
    }
    void finish();
    void gesture(int, const char*, double, double);
    void moduleGestures(int);
    void lightGestures(int);
};
inline void Patch::finish() {
    for (size_t i = 0; i < rackSlotCount && gestures.size() < 8; ++i) {
        if (sound.rack.modules[i].type == Module::Empty)
            continue;
        moduleGestures(int(i));
        const auto& m = sound.rack.modules[i];
        gesture(int(i), "mix", std::max(0., m.mix - .2), std::min(1., m.mix + .2));
        gesture(int(i), "level", -6, 3);
    }
}
inline void Patch::gesture(int slot, const char* field, double lo, double hi) {
    if (gestures.size() < 8)
        gestures.push_back({slot, field, lo, hi});
}
inline void Patch::moduleGestures(int slot) {
    const auto& m = sound.rack.modules[size_t(slot)];
    const auto add = [&](const char* id, double lo, double hi) { gesture(slot, id, lo, hi); };
    if (m.type == Module::Filter) {
        add("cutoff", std::max(80., m.cutoff * .5), std::min(14000., m.cutoff * 1.8));
        add("q", .55, 1.6);
    } else if (m.type == Module::Resonator) {
        add("b1_decay", .15, std::min(4., m.body[0].decay * 2));
        add("b1_brightness", .2, .85);
    } else if (m.type == Module::Granular) {
        add("density", 2, 14);
        add("grain_size", .025, .14);
    } else if (m.type == Module::Saturation) {
        add("drive", 0, 9);
        add("tone", 2000, 11000);
    } else if (m.type == Module::LowPassGate) {
        add("lg_decay", .06, 1.4);
        add("lg_tone", 1400, 12000);
    } else if (m.type == Module::SemiModular) {
        add("sm_cutoff", 350, 6000);
        add("sm_resonance", .08, .5);
    } else {
        lightGestures(slot);
    }
}
inline void Patch::lightGestures(int slot) {
    const auto& m = sound.rack.modules[size_t(slot)];
    const auto add = [&](const char* id, double lo, double hi) { gesture(slot, id, lo, hi); };
    if (m.type == Module::PowerMemory) {
        add("ps_drive", 0, 7);
        add("ps_sag", 0, .45);
    } else if (m.type == Module::SlewTexture) {
        add("sl_rise", 0, .5);
        add("sl_fall", 0, .5);
    } else if (m.type == Module::FrequencyShifter) {
        add("shift_hz", -35, 35);
        add("color", 2000, 14000);
    } else if (m.type == Module::Comb) {
        add("fx_frequency", 200, 600);
        add("fx_feedback", 0, .3);
    } else if (m.type == Module::Kick) {
        add("kk_decay", 100, 800);
        add("kk_click", 0, .45);
    } else {
        add("rate", .1, 1.4);
        add("depth", 0, .45);
    }
}
inline Patch patch01() {
    Patch p("Fondation", "Basses",
            "Basse triangle, sous-oscillateur sinus et saturation douce.", 28, 55);
    p.o(0, 0, .12);
    p.c(sub_level, -18);
    p.saturation(0, 3, .25);
    p.filter(1, 1300);
    p.envelope(.004, .18, -6);
    p.envelope(p.sound.attack, p.sound.release, p.sound.outputDb + 6.2);
    p.finish();
    return p;
}
inline Patch patch02() {
    Patch p("Bielle EBM", "Basses",
            "Impulsion serrée et filtre semi-modulaire, attaque courte.", 28, 60);
    p.o(0, 0, .93);
    p.o(0, 1, .34);
    p.c(ob_level, -21);
    p.o(1, 0, .1);
    p.module(0, Module::SemiModular, .85);
    p.r(0, "sm_cutoff", &RackParameters::smCutoff, 1400);
    p.r(0, "sm_resonance", &RackParameters::smResonance, .3);
    p.r(0, "sm_release", &RackParameters::smRelease, .35);
    p.saturation(1, 4, .25);
    p.envelope(.002, .14, -10);
    p.envelope(p.sound.attack, p.sound.release, p.sound.outputDb + 12.4);
    p.finish();
    return p;
}
inline Patch patch03() {
    Patch p("Reese de cave", "Basses",
            "Trois scies désaccordées, grave sinus et affaissement léger.", 28, 55);
    p.osc(0, OscType::Super);
    p.o(0, 1, 3);
    p.o(0, 2, 11);
    p.c(sub_level, -19);
    p.filter(0, 1900);
    p.module(1, Module::PowerMemory, .3);
    p.light(1, ps_sag, .18);
    p.envelope(.02, .35, -8);
    p.envelope(p.sound.attack, p.sound.release, p.sound.outputDb + 6.2);
    p.finish();
    return p;
}
inline Patch patch04() {
    Patch p("Morsure FM", "Basses",
            "Rapports harmoniques et modulation courte, basse lisible.", 28, 60);
    p.osc(0, OscType::Fm);
    p.o(0, 0, 3);
    p.o(0, 2, 1.8);
    p.o(0, 9, .18);
    p.o(0, 10, .22);
    p.filter(0, 3800);
    p.saturation(1, 2.5, .2);
    p.envelope(.003, .22, -9);
    p.envelope(p.sound.attack, p.sound.release, p.sound.outputDb + 11.1);
    p.finish();
    return p;
}
inline Patch patch05() {
    Patch p("Acide souple", "Basses",
            "Scie et enveloppe VCF dosée ; couleur acide, pas une émulation 303.", 32, 64);
    p.o(0, 0, .56);
    p.module(0, Module::SemiModular, 1);
    p.r(0, "sm_cutoff", &RackParameters::smCutoff, 950);
    p.r(0, "sm_resonance", &RackParameters::smResonance, .38);
    p.r(0, "sm_decay", &RackParameters::smDecay, .19);
    p.saturation(1, 2, .2);
    p.envelope(.002, .16, -10);
    p.envelope(p.sound.attack, p.sound.release, p.sound.outputDb + 14.3);
    p.finish();
    return p;
}
inline Patch patch06() {
    Patch p("Cable grave", "Basses",
            "Corde pincée, double corps court et porte optique.", 28, 60);
    p.osc(0, OscType::Corde);
    p.o(0, 3, .65);
    p.o(0, 6, .5);
    p.body(0, .55, .45, .35);
    p.lpg(1, .4);
    p.envelope(.002, .38, -7);
    p.envelope(p.sound.attack, p.sound.release, p.sound.outputDb + 1.5);
    p.finish();
    return p;
}
inline Patch patch07() {
    Patch p("Lame sync", "Stabs et plucks",
            "Deux analogiques avec sync partielle et harmoniques métalliques.", 48, 84);
    p.o(0, 0, .65);
    p.c(ob_level, -24);
    p.c(ob_octave, 1);
    p.o(1, 0, .54);
    p.c(sync_amount, .3);
    p.filter(0, 5600, .85);
    p.saturation(1, 2, .18);
    p.envelope(.006, .28, -10);
    p.envelope(p.sound.attack, p.sound.release, p.sound.outputDb + 19.0);
    p.finish();
    return p;
}
inline Patch patch08() {
    Patch p("Prisme de phase", "Stabs et plucks",
            "Distorsion de phase, porte optique et mouvement de phaser.", 48, 84);
    p.osc(0, OscType::DistorsionPhase);
    p.o(0, 0, 3);
    p.o(0, 1, .36);
    p.lpg(0, .45);
    p.module(1, Module::Phaser, .25);
    p.r(1, "rate", &RackParameters::rate, .29);
    p.r(1, "depth", &RackParameters::depth, .22);
    p.envelope(.006, .45, -8);
    p.envelope(p.sound.attack, p.sound.release, p.sound.outputDb + 14.2);
    p.finish();
    return p;
}
inline Patch patch09() {
    Patch p("Voix froide", "Stabs et plucks",
            "Voyelles tenues courtes et contour adouci.", 48, 79);
    p.osc(0, OscType::Formant);
    p.o(0, 3, 1.6);
    p.o(0, 9, .08);
    p.filter(0, 6500);
    p.module(1, Module::SlewTexture, .3);
    p.light(1, sl_rise, .18);
    p.light(1, sl_fall, .24);
    p.envelope(.025, .5, -9);
    p.envelope(p.sound.attack, p.sound.release, p.sound.outputDb + 15.1);
    p.finish();
    return p;
}
inline Patch patch10() {
    Patch p("Pincee de cuivre", "Stabs et plucks",
            "Triangle replié, résonance dosée et attaque de cuivre.", 43, 79);
    p.osc(0, OscType::Replieur);
    p.o(0, 2, .22);
    p.o(0, 8, .15);
    p.body(0, .6, .63, .28);
    p.lpg(1, .32);
    p.envelope(.004, .34, -10);
    p.envelope(p.sound.attack, p.sound.release, p.sound.outputDb + -1.8);
    p.finish();
    return p;
}
inline Patch patch11() {
    Patch p("Stab de beton", "Stabs et plucks",
            "Machine à cordes sans accord fixe, filtre bande et mémoire de puissance.", 43, 76);
    p.osc(0, OscType::MachineCordes);
    p.o(0, 7, .24);
    p.o(0, 10, 0);
    p.filter(0, 1800, .85, 2);
    p.module(1, Module::PowerMemory, .35);
    p.light(1, ps_drive, 4);
    p.light(1, ps_sag, .2);
    p.envelope(.008, .24, -6);
    p.envelope(p.sound.attack, p.sound.release, p.sound.outputDb + 13.7);
    p.finish();
    return p;
}
inline Patch patch12() {
    Patch p("Cloche sourde", "Stabs et plucks",
            "FM inharmonique contrôlée et double corps sombre ; couleur de cloche.", 48, 84);
    p.osc(0, OscType::Fm);
    p.o(0, 0, 15);
    p.o(0, 2, 1.15);
    p.o(0, 3, 6);
    p.o(0, 4, .3);
    p.o(0, 9, .32);
    p.o(0, 10, .05);
    p.body(0, 1.2, .45, .22);
    p.filter(1, 5000);
    p.envelope(.002, 1.2, -8);
    p.envelope(p.sound.attack, p.sound.release, p.sound.outputDb + -8.1);
    p.finish();
    return p;
}
inline Patch patch13() {
    Patch p("Cordes de nuit", "Nappes",
            "Ensemble de cordes, triangle discret, filtre et phaser lent.", 43, 79);
    p.osc(0, OscType::MachineCordes);
    p.o(0, 7, .5);
    p.o(0, 14, .07);
    p.c(ob_level, -27);
    p.o(1, 0, .05);
    p.filter(0, 4200);
    p.module(1, Module::Phaser, .2);
    p.r(1, "rate", &RackParameters::rate, .12);
    p.envelope(.65, 1.7, -10);
    p.envelope(p.sound.attack, p.sound.release, p.sound.outputDb + 19.1);
    p.finish();
    return p;
}
inline Patch patch14() {
    Patch p("Choeur de cendre", "Nappes",
            "Deux voyelles, nuage discret et registre médium.", 48, 79);
    p.osc(0, OscType::Formant);
    p.o(0, 3, .6);
    p.o(0, 9, .12);
    p.osc(1, OscType::Formant);
    p.o(1, 3, 2.6);
    p.c(ob_level, -22);
    p.c(ob_fine, 4);
    p.filter(0, 5200);
    p.grain(1, .19, .1, 5);
    p.envelope(.8, 1.8, -9);
    p.envelope(p.sound.attack, p.sound.release, p.sound.outputDb + 18.8);
    p.finish();
    return p;
}
inline Patch patch15() {
    Patch p("Verre harmonique", "Nappes",
            "Douze harmoniques accordées, sans étirement, mouvement doux.", 48, 84);
    p.osc(0, OscType::Additif);
    p.o(0, 0, 12);
    p.o(0, 1, .7);
    p.o(0, 5, 0);
    p.o(0, 13, .04);
    p.filter(0, 7000);
    p.module(1, Module::Phaser, .18);
    p.r(1, "rate", &RackParameters::rate, .18);
    p.envelope(.45, 1.5, -8);
    p.envelope(p.sound.attack, p.sound.release, p.sound.outputDb + 11.3);
    p.finish();
    return p;
}
inline Patch patch16() {
    Patch p("Resonance fantome", "Nappes",
            "Table formant, double corps et nuage au fond du son.", 43, 79);
    p.osc(0, OscType::TableOnde);
    p.o(0, 0, 5);
    p.o(0, 1, .36);
    p.body(0, 1.4, .5, .3);
    p.grain(1, .22, .11, 6);
    p.filter(2, 5300);
    p.envelope(.6, 1.8, -10);
    p.envelope(p.sound.attack, p.sound.release, p.sound.outputDb + 2.0);
    p.finish();
    return p;
}
inline Patch patch17() {
    Patch p("Membrane liquide", "Nappes",
            "FM harmonique puis grains longs et double corps amorti.", 43, 79);
    p.osc(0, OscType::Fm);
    p.o(0, 2, .65);
    p.o(0, 10, .65);
    p.grain(0, .24, .12, 6);
    p.body(1, 1.1, .42, .3);
    p.filter(2, 5000);
    p.envelope(.35, 1.4, -10);
    p.envelope(p.sound.attack, p.sound.release, p.sound.outputDb + -8.4);
    p.finish();
    return p;
}
inline Patch patch18() {
    Patch p("Table crepusculaire", "Nappes",
            "Growl doux et triangle, porte tenue puis granulaire Live.", 43, 79);
    p.osc(0, OscType::TableOnde);
    p.o(0, 0, 6);
    p.o(0, 1, .22);
    p.o(0, 3, .04);
    p.c(ob_level, -28);
    p.o(1, 0, 0);
    p.lpg(0, .8, true);
    p.grain(1, .18, .09, 5, 1);
    p.envelope(.7, 1.6, -9);
    p.envelope(p.sound.attack, p.sound.release, p.sound.outputDb + 15.8);
    p.finish();
    return p;
}
inline Patch patch19() {
    Patch p("Kick atelier", "Percussions",
            "Clic puis corps de kick ; MIDI 57 donne environ 55 Hz avec accord -24.", 45, 69);
    p.osc(0, OscType::Excitation);
    p.o(0, 0, 0);
    p.o(0, 1, 2);
    p.module(0, Module::Kick, 1);
    p.saturation(1, 2, .16);
    p.filter(2, 7000);
    p.envelope(.001, .5, -9);
    p.envelope(p.sound.attack, p.sound.release, p.sound.outputDb + -2.2);
    p.finish();
    return p;
}
inline Patch patch20() {
    Patch p("Tom rituel", "Percussions",
            "Coup de bruit et résonateurs accordés, frappe ronde.", 36, 72);
    p.osc(0, OscType::Excitation);
    p.o(0, 0, 2);
    p.o(0, 1, 6);
    p.body(0, .55, .37, .88);
    p.lpg(1, .5);
    p.envelope(.001, .7, -6);
    p.envelope(p.sound.attack, p.sound.release, p.sound.outputDb + 1.0);
    p.finish();
    return p;
}
inline Patch patch21() {
    Patch p("Bois electrique", "Percussions",
            "Faible FM non entière, porte courte et aigu arrondi.", 43, 84);
    p.osc(0, OscType::Fm);
    p.o(0, 0, 4);
    p.o(0, 2, .4);
    p.o(0, 3, 6);
    p.o(0, 4, .12);
    p.o(0, 10, .05);
    p.lpg(0, .16);
    p.filter(1, 4600);
    p.envelope(.001, .3, -6);
    p.envelope(p.sound.attack, p.sound.release, p.sound.outputDb + 11.9);
    p.finish();
    return p;
}
inline Patch patch22() {
    Patch p("Tole vivante", "Percussions",
            "Plaque métallique à six modes ; objet inharmonique, pas une voix tonale.", 36, 79);
    p.osc(0, OscType::Metal);
    p.o(0, 0, 2);
    p.o(0, 1, .7);
    p.o(0, 4, 6);
    p.body(0, .5, .45, .2);
    p.saturation(1, 2, .16);
    p.envelope(.001, 1, -8);
    p.envelope(p.sound.attack, p.sound.release, p.sound.outputDb + 0.6);
    p.finish();
    return p;
}
inline Patch patch23() {
    Patch p("Claques seches", "Percussions",
            "Trois claques bruitées, écart 11 ms ; percussion non mélodique.", 48, 79);
    p.osc(0, OscType::Excitation);
    p.o(0, 0, 5);
    p.o(0, 6, 3);
    p.o(0, 7, 11);
    p.o(0, 9, 10);
    p.filter(0, 2200, .75, 2);
    p.saturation(1, 3, .25);
    p.envelope(.001, .2, -5);
    p.envelope(p.sound.attack, p.sound.release, p.sound.outputDb + 15.9);
    p.finish();
    return p;
}
inline Patch patch24() {
    Patch p("Hat contenu", "Percussions",
            "Bruit blanc filtré en aigu et porte optique très courte.", 48, 84);
    p.osc(0, OscType::Bruit);
    p.o(0, 1, 8500);
    p.o(0, 2, .85);
    p.filter(0, 5800, .707, 1);
    p.lpg(1, .075);
    p.light(1, lg_tone, 14000);
    p.envelope(.001, .1, -4);
    p.envelope(p.sound.attack, p.sound.release, p.sound.outputDb + 10.5);
    p.finish();
    return p;
}
inline Patch patch25() {
    Patch p("Pilier sombre", "Textures",
            "Deux triangles, résonance sombre ; fondation tonale pour les textures.", 28, 67);
    p.o(0, 0, .05);
    p.c(ob_level, -22);
    p.o(1, 0, .1);
    p.c(ob_fine, -3);
    p.body(0, 1.1, .38, .4);
    p.filter(1, 2200);
    p.envelope(.08, .9, -9);
    p.envelope(p.sound.attack, p.sound.release, p.sound.outputDb + -8.8);
    p.finish();
    return p;
}
inline Patch patch26() {
    Patch p("Poussiere metallique", "Textures",
            "FM légère, nuage et décalage à zéro au départ pour garder la hauteur.", 43, 79);
    p.osc(0, OscType::Fm);
    p.o(0, 2, 1);
    p.grain(0, .26, .07, 8);
    p.module(1, Module::FrequencyShifter, .13);
    p.r(1, "shift_hz", &RackParameters::shiftHz, 0);
    p.filter(2, 6200);
    p.envelope(.06, .9, -10);
    p.envelope(p.sound.attack, p.sound.release, p.sound.outputDb + 15.4);
    p.finish();
    return p;
}
inline Patch patch27() {
    Patch p("Orgue fracture", "Textures",
            "Escalier numérique, douze bits, arpège coupé et grains synchronisés.", 36, 79);
    p.osc(0, OscType::NumeriqueSale);
    p.o(0, 0, 4);
    p.o(0, 4, 12);
    p.o(0, 5, 0);
    p.o(0, 8, 0);
    p.body(0, .7, .5, .25);
    p.grain(1, .2, .08, 7, 3);
    p.filter(2, 5200);
    p.envelope(.04, .6, -10);
    p.envelope(p.sound.attack, p.sound.release, p.sound.outputDb + -4.9);
    p.finish();
    return p;
}
inline Patch patch28() {
    Patch p("Tuyauterie", "Textures",
            "Bruit dans le double corps ; peigne fixe discret, sans suivi de clavier.", 36, 72);
    p.osc(0, OscType::Bruit);
    p.o(0, 0, 1);
    p.o(0, 1, 1600);
    p.body(0, 1.4, .6, .92);
    p.module(1, Module::Comb, .09);
    p.r(1, "fx_frequency", &RackParameters::fxFrequency, 330);
    p.r(1, "fx_feedback", &RackParameters::fxFeedback, .12);
    p.filter(2, 4200);
    p.envelope(.025, 1.3, -5);
    p.envelope(p.sound.attack, p.sound.release, p.sound.outputDb + -2.8);
    p.finish();
    return p;
}
inline Patch patch29() {
    Patch p("Pluie accordee", "Textures",
            "Corde, petits grains et résonateurs accordés, sans transposition aléatoire.", 43, 84);
    p.osc(0, OscType::Corde);
    p.o(0, 3, 1.2);
    p.grain(0, .3, .065, 9);
    p.body(1, 1.1, .6, .3);
    p.filter(2, 6500);
    p.envelope(.004, 1.2, -8);
    p.envelope(p.sound.attack, p.sound.release, p.sound.outputDb + -1.3);
    p.finish();
    return p;
}
inline Patch patch30() {
    Patch p("Rituel des debris", "Textures",
            "Bruit excité avec faible tenue, double corps et nuage percussif.", 36, 76);
    p.osc(0, OscType::Excitation);
    p.o(0, 0, 2);
    p.o(0, 1, 14);
    p.o(0, 10, .035);
    p.body(0, .8, .55, .72);
    p.grain(1, .2, .08, 6);
    p.lpg(2, .6);
    p.envelope(.008, .9, -6);
    p.c(oa_level, -3);
    p.envelope(p.sound.attack, p.sound.release, p.sound.outputDb + 29.3);
    p.finish();
    return p;
}
inline const std::vector<Patch>& bank() {
    static const std::vector<Patch> sounds{
        patch01(), patch02(), patch03(), patch04(), patch05(), patch06(),
        patch07(), patch08(), patch09(), patch10(), patch11(), patch12(),
        patch13(), patch14(), patch15(), patch16(), patch17(), patch18(),
        patch19(), patch20(), patch21(), patch22(), patch23(), patch24(),
        patch25(), patch26(), patch27(), patch28(), patch29(), patch30(),
    };
    return sounds;
}
} // namespace anks::factory
