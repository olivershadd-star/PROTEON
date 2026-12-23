#pragma once
#include "RackSchema.h"
#include <array>
#include <cstddef>
namespace anks {
// Reglages des modules de « vie » (1.12) : DERIVE et BANDE, puis KICK (1.12.3).
// Tableau separe des modules legers : les numeros des macros deja enregistres ne bougent pas.
enum LifeField : int {
    dr_amount,
    dr_speed,
    dr_character,
    dr_pitch,
    dr_modules,
    dr_start,
    dr_spread,
    tp_push,
    tp_warmth,
    tp_speed,
    tp_wow,
    tp_flutter,
    tp_hiss,
    tp_bass,
    tp_worn,
    kk_tune,
    kk_sweep,
    kk_time,
    kk_curve,
    kk_decay,
    kk_click,
    lifeFieldCount
};
// Groupes 25 et 26 = Module::Drift et Module::Tape (voir RackTypes.h ;
// ce fichier est inclus avant la declaration des noms).
inline constexpr int lifeDriftGroup = 25;
inline constexpr int lifeTapeGroup = 26;
// Groupe 27 = Module::Kick (1.12.3), reglages ajoutes en fin de tableau.
inline constexpr int lifeKickGroup = 27;
// Groupes 28 et 29 = Module::Control1 et Module::Control2 (1.14.0) : aucun reglage propre, ils pilotent
// les reglages du chassis affiches sur leur ecran.
inline constexpr int lifeControl1Group = 28, lifeControl2Group = 29;
inline constexpr std::array<RackField, lifeFieldCount> lifeFields{{
    {"dr_amount", "Quantite", 0.0f, 1.0f, 0.001f, 0.3f, lifeDriftGroup, 0.5f},
    {"dr_speed", "Vitesse s", 0.5f, 30.0f, 0.01f, 5.0f, lifeDriftGroup, 0.4f},
    {"dr_character", "Caractere", 0.0f, 2.0f, 1.0f, 2.0f, lifeDriftGroup, 1.0f},
    {"dr_pitch", "Hauteur cents", 0.0f, 50.0f, 0.01f, 10.0f, lifeDriftGroup, 0.5f},
    {"dr_modules", "Modules", 0.0f, 1.0f, 0.001f, 0.3f, lifeDriftGroup, 0.5f},
    {"dr_start", "Depart aleatoire", 0.0f, 1.0f, 0.001f, 1.0f, lifeDriftGroup, 1.0f},
    {"dr_spread", "Ecart entre voix", 0.0f, 1.0f, 0.001f, 0.6f, lifeDriftGroup, 1.0f},
    {"tp_push", "Pousser dB", -12.0f, 18.0f, 0.01f, 0.0f, lifeTapeGroup, 1.0f},
    {"tp_warmth", "Chaleur", 0.0f, 1.0f, 0.001f, 0.3f, lifeTapeGroup, 1.0f},
    {"tp_speed", "Vitesse bande", 0.0f, 3.0f, 1.0f, 2.0f, lifeTapeGroup, 1.0f},
    {"tp_wow", "Wow", 0.0f, 1.0f, 0.0001f, 0.05f, lifeTapeGroup, 0.35f},
    {"tp_flutter", "Flutter", 0.0f, 1.0f, 0.0001f, 0.05f, lifeTapeGroup, 0.35f},
    {"tp_hiss", "Souffle", 0.0f, 1.0f, 0.001f, 0.05f, lifeTapeGroup, 0.4f},
    {"tp_bass", "Grave intact", 0.0f, 1.0f, 1.0f, 1.0f, lifeTapeGroup, 1.0f},
    {"tp_worn", "Abime", 0.0f, 1.0f, 0.001f, 0.0f, lifeTapeGroup, 0.5f},
    {"kk_tune", "Accord demi-tons", -24.0f, 24.0f, 0.01f, 0.0f, lifeKickGroup, 1.0f},
    {"kk_sweep", "Balayage demi-tons", 0.0f, 48.0f, 0.01f, 30.0f, lifeKickGroup, 1.0f},
    {"kk_time", "Temps de chute ms", 5.0f, 200.0f, 0.1f, 45.0f, lifeKickGroup, 0.5f},
    {"kk_curve", "Courbe", 0.0f, 1.0f, 0.001f, 0.5f, lifeKickGroup, 1.0f},
    {"kk_decay", "Longueur ms", 50.0f, 2000.0f, 1.0f, 350.0f, lifeKickGroup, 0.4f},
    {"kk_click", "Clic", 0.0f, 1.0f, 0.001f, 0.2f, lifeKickGroup, 1.0f},
}};
struct LifeParameters {
    std::array<double, lifeFieldCount> v{};
    LifeParameters() {
        for (std::size_t i = 0; i < v.size(); ++i)
            v[i] = lifeFields[i].initial;
    }
    double operator[](int i) const { return v[std::size_t(i)]; }
    double& operator[](int i) { return v[std::size_t(i)]; }
};
inline bool isLife(int t) {
    return t == lifeDriftGroup || t == lifeTapeGroup || t == lifeKickGroup || t == lifeControl1Group ||
           t == lifeControl2Group;
}
} // namespace anks
