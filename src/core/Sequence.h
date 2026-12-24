// PROTEON - ANKS Labs
// Le sequenceur KINETAKT de PROTEON : trigs, conditions, hasard, retrigs, arpege, pas verrouilles.
// Le jeu ne depend que de la position : le direct et la boucle calculee jouent exactement la meme chose.
#pragma once
#include "Project.h"

namespace proteon
{
struct NoteEv
{
    int offset = 0, note = 48;
    float vel = 0.8f;
    bool on = false, legato = false;
};

struct StepEv
{
    int offset = 0, step = 0;
    double at = 0;
}; // un pas vient d'agir (note, ou locks seuls)

class SequencePlayer
{
public:
    // above : pistes voisines pour NEI, gardees par l'appelant. clip16 : duree de la boucle calculee. Sans allocation.
    void setPattern (const Pattern&, double clip16, const std::vector<Pattern>* above = nullptr);

    void setFill (bool f) { fill = f; }

    int process (double pos16, int n, double sr, double bpm, bool playing, NoteEv* out, int maxOut,
        StepEv* steps = nullptr, int maxSteps = 0, int* numSteps = nullptr);
    void reset ();
    bool passes (juce::int64 k); // ce pas joue-t-il a ce passage ? (pour les tests)
private:
    const Pattern& at (int d) const { return d == 0 ? pat : (*above)[(size_t) d - 1]; }

    int depth () const { return above ? (int) std::min<size_t> (above->size(), 16) : 0; }

    juce::int64 inClip (int d, juce::int64 k) const
    {
        const auto w = wrap[(size_t) d];
        return ((k % w) + w) % w;
    }

    const Step& step (int d, juce::int64 k) const { return at (d).steps[(size_t) (inClip (d, k) % at (d).length)]; }

    double timeOf (int d, juce::int64 k) const; // en doubles-croches

    int chanceOf (int d, const Step& s) const { return s.prob * at (d).prob / 100; }

    bool lucky (int d, juce::int64 k) const;
    bool pass (int d, juce::int64 k, int budget) const;
    bool last (int d, juce::int64 k, int budget) const; // resultat du dernier pas conditionnel, jusqu'a k compris
    bool neighbour (int d, juce::int64 k, int budget) const;
    void begin (const Step&, double t, juce::int64 k);

    Pattern pat;
    const std::vector<Pattern>* above = nullptr;
    std::array<juce::int64, 17> wrap {};
    bool fill = false;
    double cursor = -1, offAt = 1e18;
    int held = -1;
    bool slideHold = false;

    struct Run
    {
        bool on = false, arp = false, slide = false;
        double next = 0, end = 0, delta = 1, gate = 0.75;
        int count = 0, size = 1, vel = 100;
        juce::int64 k = 0;
        double slideOff = 0;
        std::array<int, 16> notes {};
    } run;
};
} // namespace proteon
