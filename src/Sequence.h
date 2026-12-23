// PROTEON - ANKS Labs
// Un seul lecteur de sequence : le lecteur Kinetakt de MODULAR, alimente par les donnees de PROTEON.
#pragma once
#include "Project.h"

namespace proteon
{
struct NoteEv { int offset = 0, note = 48; float vel = 0.8f; bool on = false, legato = false; };

class SequencePlayer
{
public:
    SequencePlayer();
    ~SequencePlayer();
    void setPattern (const Pattern&);                         // sans allocation
    // Rend les notes de n echantillons a partir de pos16. Se recale seul si la position saute.
    int process (double pos16, int n, double sr, double bpm, bool playing, NoteEv* out, int maxOut);
    void reset();
private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
} // namespace proteon
