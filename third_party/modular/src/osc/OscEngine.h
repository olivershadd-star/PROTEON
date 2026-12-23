#pragma once
#include "../OscSchema.h"
#include "OscCommon.h"
namespace anks::osc {
// Ce que l'emplacement donne a son type a chaque echantillon.
struct OscIn {
    double pm = 0;         // modulation de phase recue (en cycles) : FM de B vers A
    double env = 0;        // enveloppe de modulation du chassis (0..1)
    double shapeMod = 0;   // Poly Mod vers la forme (-1..1)
    double widthMod = 0;   // Poly Mod vers la largeur (-1..1)
    double pitchRatio = 1; // Poly Mod vers la hauteur (multiplie la frequence)
};
// Debut de note : phase de depart, phase gardee (Depart libre), graine, velocite, note jouee.
struct OscStart {
    double phase = 0;
    bool keepPhase = false;
    uint32_t seed = 1;
    double velocity = 1;
    double note = 60;
};
// Phase principale partagee par les types qui lisent une phase : sync et FM de B vers A.
struct PhaseCore {
    double phase = 0, increment = 0, wrapTime = 0;
    bool wrapped = false;
    // Avance d'un echantillon ; wrapTime = temps ecoule depuis le tour (en echantillons, 0..1).
    void advance(double inc) {
        phase += inc;
        wrapped = phase >= 1;
        if (wrapped) {
            phase -= std::floor(phase);
            wrapTime = inc > 0 ? std::min(1., phase / inc) : 0;
        }
    }
};
} // namespace anks::osc
