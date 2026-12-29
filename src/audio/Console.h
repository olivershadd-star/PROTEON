// PROTEON - ANKS Labs
// Les traitements de la table de mixage : coupe-bas, coupe-haut et egaliseur d'une tranche, limiteur du master.
#pragma once
#include "../core/Project.h"

namespace proteon
{
// Un filtre stereo qui supporte d'etre regle pendant qu'il joue (forme "SVF" d'Andrew Simper).
// Chaque reglage donne un but ; glide (n) l'atteint en n echantillons, sans marche d'escalier.
class Svf
{
public:
    void cut (bool high, double hz, double q, double sr); // high : garde l'aigu (coupe-bas), sinon garde le grave
    void bell (double hz, double q, double db, double sr);
    void shelf (bool high, double hz, double db, double sr);
    void glide (int samples);

    void next (float& l, float& r)
    {
        for (size_t i = 0; i < now.size(); ++i)
            now[i] += step[i];
        l = pass (memory[0], l);
        r = pass (memory[1], r);
    }

    void reset()
    {
        memory[0] = memory[1] = {};
        fresh = true;
    }

private:
    struct Memory
    {
        double a = 0, b = 0;
    };

    using Values = std::array<double, 6>; // a1, a2, a3 puis le dosage m0, m1, m2

    void aim (double g, double k, double m0, double m1, double m2, bool neutralStart);

    float pass (Memory& s, float x) const
    {
        const double v3 = x - s.b, v1 = now[0] * s.a + now[1] * v3, v2 = s.b + now[1] * s.a + now[2] * v3;
        s.a = 2 * v1 - s.a;
        s.b = 2 * v2 - s.b;
        return (float) (now[3] * x + now[4] * v1 + now[5] * v2);
    }

    Values now {}, goal {}, step {};
    Memory memory[2];
    bool fresh = true;
};

// Une tranche : 24 dB par octave pour les coupes, trois bandes. A plat, le son passe sans etre touche.
class ToneFilter
{
public:
    void prepare (double sr);
    void process (float* l, float* r, int n, const Tone& wanted);

private:
    static constexpr int kStep = 32; // les reglages glissent par pas de 32 echantillons
    void block (float* l, float* r, int n, const Tone& wanted);
    void runCut (std::array<Svf, 2>&, float& wet, bool on, float* l, float* r, int n) const;
    static void run (Svf&, float* l, float* r, int n);

    double sr = 48000;
    Tone now;
    std::array<Svf, 2> lowCut, highCut;
    Svf low, mid, high;
    float lowWet = 0, highWet = 0; // les coupes entrent et sortent en fondu
};

struct LimiterSettings
{
    bool on = true, loud = false; // loud : FORT
    float ceilingDb = -1, pushDb = 0;
};

// Limiteur qui lit 5 ms d'avance : il baisse le volume en douceur avant le coup, au lieu de le raboter
class Limiter
{
public:
    void prepare (double sr);
    void process (float* l, float* r, int n, const LimiterSettings&);

    int latency() const { return ahead; }

    float reductionDb() const { return shown; } // ce qu'il retient, en dB positifs

private:
    double lowest (double need); // plus petit volume demande sur la fenetre
    double sr = 48000;
    int ahead = 240, at = 0;
    juce::int64 clock = 0;
    std::vector<float> dl, dr;                          // le son en attente
    std::vector<double> smooth;                         // moyenne glissante du volume
    std::vector<std::pair<juce::int64, double>> window; // file des minimums
    int first = 0, count = 0;
    double held = 1, sum = 0, push = 1, ceiling = 0.89;
    float shown = 0;
};

// COLLE : un compresseur doux sur le mix entier. A zero, le son passe sans etre touche
class Glue
{
public:
    void prepare (double sr);
    void process (float* l, float* r, int n, float amount); // 0 a 1

    float reductionDb() const { return shown; }

private:
    double sr = 48000, held = 0; // held : ce qu'il retient, en dB
    float dose = 0, shown = 0;
};

// Niveau de depart d'un son tire : volume moyen de son role, sans que ses coups depassent la reserve
float autoLevel (const String& role, float rmsDb, float peakDb);
} // namespace proteon
