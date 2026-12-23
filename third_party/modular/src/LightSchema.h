#pragma once
#include "RackSchema.h"
#include <array>
namespace anks {
enum LightField : int {
    lg_attack,
    lg_decay,
    lg_tone,
    lg_couple,
    lg_drive,
    lg_bleed,
    lg_bias,
    lg_response,
    lg_mode,
    lg_resonance,
    sl_rise,
    sl_fall,
    sl_focus,
    sl_asym,
    sl_follow,
    sl_color,
    sl_bass,
    sl_drive,
    sl_hpf,
    sl_stereo,
    ps_drive,
    ps_sag,
    ps_attack,
    ps_recover,
    ps_color,
    ps_bias,
    ps_sensitivity,
    ps_stereo,
    ps_curve,
    ps_floor,
    ps_hpf,
    ef_sensitivity,
    ef_attack,
    ef_release,
    ef_curve,
    ef_amount,
    ef_smooth,
    ef_offset,
    ef_target,
    ef_target2,
    ef_amount2,
    ef_target3,
    ef_amount3,
    ef_target4,
    ef_amount4,
    lightFieldCount
};
inline constexpr std::array<RackField, lightFieldCount> lightFields{{
    {"lg_attack", "Attaque s", 0.0005f, 0.3f, 0.0001f, 0.003f, 20, 0.4f},
    {"lg_decay", "Decroissance s", 0.01f, 4.0f, 0.001f, 0.3f, 20, 0.4f},
    {"lg_tone", "Ouverture Hz", 100.0f, 18000.0f, 1.0f, 6000.0f, 20, 0.3f},
    {"lg_couple", "Couplage timbre", 0.0f, 1.0f, 0.001f, 0.8f, 20, 1.0f},
    {"lg_drive", "Drive dB", 0.0f, 12.0f, 0.01f, 0.0f, 20, 0.6f},
    {"lg_bleed", "Fuite des aigus", 0.0f, 1.0f, 0.001f, 0.05f, 20, 1.0f},
    {"lg_bias", "Ouverture minimum", 0.0f, 1.0f, 0.001f, 0.0f, 20, 1.0f},
    {"lg_response", "Courbe optique", 0.25f, 4.0f, 0.001f, 2.0f, 20, 0.6f},
    {"lg_mode", "Frappe / tenu", 0.0f, 1.0f, 1.0f, 0.0f, 20, 1.0f},
    {"lg_resonance", "Resonance", 0.5f, 2.0f, 0.001f, 0.65f, 20, 1.0f},
    {"sl_rise", "Contour montant", 0.0f, 1.0f, 0.001f, 0.35f, 21, 1.0f},
    {"sl_fall", "Contour descendant", 0.0f, 1.0f, 0.001f, 0.35f, 21, 1.0f},
    {"sl_focus", "Separation Hz", 40.0f, 16000.0f, 1.0f, 700.0f, 21, 0.3f},
    {"sl_asym", "Asymetrie", -1.0f, 1.0f, 0.001f, 0.0f, 21, 1.0f},
    {"sl_follow", "Suivi dynamique", 0.0f, 1.0f, 0.001f, 0.0f, 21, 1.0f},
    {"sl_color", "Couleur Hz", 1000.0f, 20000.0f, 1.0f, 18000.0f, 21, 0.4f},
    {"sl_bass", "Traitement graves", 0.0f, 1.0f, 0.001f, 0.0f, 21, 1.0f},
    {"sl_drive", "Entree dB", 0.0f, 12.0f, 0.01f, 0.0f, 21, 0.6f},
    {"sl_hpf", "Coupe-bas Hz", 20.0f, 1000.0f, 1.0f, 20.0f, 21, 0.4f},
    {"sl_stereo", "Ecart stereo", -1.0f, 1.0f, 0.001f, 0.0f, 21, 1.0f},
    {"ps_drive", "Drive dB", 0.0f, 18.0f, 0.01f, 3.0f, 22, 0.6f},
    {"ps_sag", "Affaissement", 0.0f, 1.0f, 0.001f, 0.35f, 22, 1.0f},
    {"ps_attack", "Decharge s", 0.001f, 0.3f, 0.001f, 0.015f, 22, 0.4f},
    {"ps_recover", "Recuperation s", 0.01f, 4.0f, 0.001f, 0.5f, 22, 0.4f},
    {"ps_color", "Couleur Hz", 1000.0f, 20000.0f, 1.0f, 16000.0f, 22, 0.4f},
    {"ps_bias", "Biais", -0.5f, 0.5f, 0.001f, 0.0f, 22, 1.0f},
    {"ps_sensitivity", "Sensibilite dB", -24.0f, 24.0f, 0.01f, 0.0f, 22, 1.0f},
    {"ps_stereo", "Liaison stereo", 0.0f, 1.0f, 0.001f, 1.0f, 22, 1.0f},
    {"ps_curve", "Courbe reservoir", 0.25f, 4.0f, 0.001f, 1.0f, 22, 0.6f},
    {"ps_floor", "Reserve minimum", 0.05f, 1.0f, 0.001f, 0.15f, 22, 1.0f},
    {"ps_hpf", "Coupe-bas Hz", 20.0f, 1000.0f, 1.0f, 20.0f, 22, 0.4f},
    {"ef_sensitivity", "Sensibilite dB", -24.0f, 24.0f, 0.01f, 0.0f, 23, 1.0f},
    {"ef_attack", "Attaque s", 0.0005f, 0.3f, 0.0001f, 0.01f, 23, 0.4f},
    {"ef_release", "Relachement s", 0.005f, 3.0f, 0.001f, 0.2f, 23, 0.4f},
    {"ef_curve", "Courbe", 0.25f, 4.0f, 0.001f, 1.0f, 23, 0.6f},
    {"ef_amount", "Amplitude 1", -1.0f, 1.0f, 0.001f, 0.25f, 23, 1.0f},
    {"ef_smooth", "Lissage s", 0.001f, 0.5f, 0.001f, 0.02f, 23, 0.4f},
    {"ef_offset", "Decalage", -1.0f, 1.0f, 0.001f, 0.0f, 23, 1.0f},
    {"ef_target", "Cible 1", -1.0f, 7.0f, 1.0f, 0.0f, 23, 1.0f},
    {"ef_target2", "Cible 2", -1.0f, 7.0f, 1.0f, -1.0f, 23, 1.0f},
    {"ef_amount2", "Amplitude 2", -1.0f, 1.0f, 0.001f, 0.0f, 23, 1.0f},
    {"ef_target3", "Cible 3", -1.0f, 7.0f, 1.0f, -1.0f, 23, 1.0f},
    {"ef_amount3", "Amplitude 3", -1.0f, 1.0f, 0.001f, 0.0f, 23, 1.0f},
    {"ef_target4", "Cible 4", -1.0f, 7.0f, 1.0f, -1.0f, 23, 1.0f},
    {"ef_amount4", "Amplitude 4", -1.0f, 1.0f, 0.001f, 0.0f, 23, 1.0f},
}};
struct LightParameters {
    std::array<double, lightFieldCount> v{};
    LightParameters() {
        for (size_t i = 0; i < v.size(); ++i)
            v[i] = lightFields[i].initial;
    }
    double operator[](int i) const { return v[size_t(i)]; }
    double& operator[](int i) { return v[size_t(i)]; }
};
// Light modules: 20..23 = Module::LowPassGate .. Module::EnvelopeFollower (see RackTypes.h;
// this file is included before the names are declared).
inline bool isLight(int t) {
    return t >= 20 && t <= 23;
}
} // namespace anks
