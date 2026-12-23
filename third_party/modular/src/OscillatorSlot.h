#pragma once
// 1.16.0 : un emplacement d'oscillateur du chassis (A ou B). Il garde un exemplaire de chaque type et fait
// sonner celui qui est choisi. Le type Historique est l'ancien oscillateur (MorphSource) sans changement.
#include "MorphSource.h"
#include "OscSchema.h"
#include "osc/OscAdditive.h"
#include "osc/OscAnalog.h"
#include "osc/OscDirty.h"
#include "osc/OscExcite.h"
#include "osc/OscFm.h"
#include "osc/OscFolder.h"
#include "osc/OscFormant.h"
#include "osc/OscMachine.h"
#include "osc/OscMetal.h"
#include "osc/OscNoise.h"
#include "osc/OscPhaseDist.h"
#include "osc/OscString.h"
#include "osc/OscSuper.h"
#include "osc/OscWavetable.h"
namespace anks {
class OscillatorSlot {
public:
    void prepare(double sr) {
        rate = sr;
        morph.prepare(sr);
        analog.prepare(sr);
        table.prepare(sr);
        fm.prepare(sr);
        formant.prepare(sr);
        noise.prepare(sr);
        dirty.prepare(sr);
        excite.prepare(sr);
        superSaw.prepare(sr);
        folder.prepare(sr);
        phaseDist.prepare(sr);
        additive.prepare(sr);
        string.prepare(sr);
        metal.prepare(sr);
        machine.prepare(sr);
        pending = 0;
    }
    void setUserTable(const osc::WaveBank* user) { table.setUserTable(user); }
    // Reglages du type (bloc audio) ; legacy = forme et largeur du type Historique.
    void configure(OscType t, const OscValues& k, double hz, double legacyMorph, double legacyWidth) {
        const bool changed = t != type;
        type = t;
        frequency = hz;
        morphTarget = legacyMorph;
        if (t == OscType::Historique) {
            morph.configure(hz, legacyMorph);
            morph.setWidth(legacyWidth);
        } else
            configureType(k, hz);
        if (changed && started)
            startType(lastStart);
    }
    void start(const osc::OscStart& s) {
        lastStart = s;
        started = true;
        pending = 0;
        startType(s);
    }
    // Sans sync : l'echantillon du type choisi.
    double next(const osc::OscIn& in) {
        if (type == OscType::Historique)
            return historic(in);
        return typed(in);
    }
    // Avec sync dosable (oscillateur B) : un echantillon de retard pour corriger le saut a la relance.
    double nextSynced(const osc::OscIn& in, bool masterWrapped, double masterTime, double amount) {
        double out = pending;
        pending = 0;
        if (amount > 0 && masterWrapped && oscInfo(type).phase) {
            const double p = phase();
            const double restart = masterTime * increment();
            const double target = osc::wrap(p + amount * (restart - p));
            const double jump = peek(target) - peek(p);
            out += jump * osc::thisBlep(masterTime);
            pending += jump * osc::nextBlep(masterTime);
            setPhase(target);
        }
        pending += next(in);
        return out;
    }
    // Tour de cycle de l'oscillateur (horloge de la sync) et temps ecoule depuis le tour.
    bool wrapped() const {
        if (type == OscType::Historique)
            return morph.cycled();
        return core().wrapped;
    }
    double wrapTime() const {
        if (type == OscType::Historique) {
            const double inc = morph.step();
            return inc > 0 ? std::min(1., morph.currentPhase() / inc) : 0;
        }
        return core().wrapTime;
    }
    OscType currentType() const { return type; }

private:
    MorphSource morph;
    osc::AnalogOsc analog;
    osc::WavetableOsc table;
    osc::FmOsc fm;
    osc::FormantOsc formant;
    osc::NoiseOsc noise;
    osc::DirtyOsc dirty;
    osc::ExciteOsc excite;
    osc::SuperOsc superSaw;
    osc::FolderOsc folder;
    osc::PhaseDistOsc phaseDist;
    osc::AdditiveOsc additive;
    osc::StringOsc string;
    osc::MetalOsc metal;
    osc::MachineOsc machine;
    osc::OscStart lastStart;
    OscType type = OscType::Historique;
    double rate = 48000, pending = 0, frequency = 220, morphTarget = 0;
    bool started = false;
    void configureType(const OscValues& k, double hz) {
        switch (type) {
            case OscType::Analogique:
                analog.configure(k, hz);
                break;
            case OscType::TableOnde:
                table.configure(k, hz);
                break;
            case OscType::Fm:
                fm.configure(k, hz);
                break;
            case OscType::Formant:
                formant.configure(k, hz);
                break;
            case OscType::Bruit:
                noise.configure(k, hz);
                break;
            case OscType::NumeriqueSale:
                dirty.configure(k, hz);
                break;
            case OscType::Excitation:
                excite.configure(k, hz);
                break;
            case OscType::Super:
                superSaw.configure(k, hz);
                break;
            case OscType::Replieur:
                folder.configure(k, hz);
                break;
            case OscType::DistorsionPhase:
                phaseDist.configure(k, hz);
                break;
            case OscType::Additif:
                additive.configure(k, hz);
                break;
            case OscType::Corde:
                string.configure(k, hz);
                break;
            case OscType::Metal:
                metal.configure(k, hz);
                break;
            case OscType::MachineCordes:
                machine.configure(k, hz);
                break;
            case OscType::Historique:
                break;
        }
    }
    void startType(const osc::OscStart& s) {
        switch (type) {
            case OscType::Historique:
                if (!s.keepPhase)
                    morph.reset(morphTarget, s.phase);
                break;
            case OscType::Analogique:
                analog.start(s);
                break;
            case OscType::TableOnde:
                table.start(s);
                break;
            case OscType::Fm:
                fm.start(s);
                break;
            case OscType::Formant:
                formant.start(s);
                break;
            case OscType::Bruit:
                noise.start(s);
                break;
            case OscType::NumeriqueSale:
                dirty.start(s);
                break;
            case OscType::Excitation:
                excite.start(s);
                break;
            case OscType::Super:
                superSaw.start(s);
                break;
            case OscType::Replieur:
                folder.start(s);
                break;
            case OscType::DistorsionPhase:
                phaseDist.start(s);
                break;
            case OscType::Additif:
                additive.start(s);
                break;
            case OscType::Corde:
                string.start(s);
                break;
            case OscType::Metal:
                metal.start(s);
                break;
            case OscType::MachineCordes:
                machine.start(s);
                break;
        }
    }
    double historic(const osc::OscIn& in) {
        if (in.pitchRatio != 1 || in.shapeMod != 0)
            morph.configure(frequency * in.pitchRatio, morphTarget + in.shapeMod * .5);
        return morph.next(in.pm);
    }
    double typed(const osc::OscIn& in) {
        switch (type) {
            case OscType::Analogique:
                return analog.next(in);
            case OscType::TableOnde:
                return table.next(in);
            case OscType::Fm:
                return fm.next(in);
            case OscType::Formant:
                return formant.next(in);
            case OscType::Bruit:
                return noise.next(in);
            case OscType::NumeriqueSale:
                return dirty.next(in);
            case OscType::Excitation:
                return excite.next(in);
            case OscType::Super:
                return superSaw.next(in);
            case OscType::Replieur:
                return folder.next(in);
            case OscType::DistorsionPhase:
                return phaseDist.next(in);
            case OscType::Additif:
                return additive.next(in);
            case OscType::Corde:
                return string.next(in);
            case OscType::Metal:
                return metal.next(in);
            case OscType::MachineCordes:
                return machine.next(in);
            case OscType::Historique:
                break;
        }
        return 0;
    }
    const osc::PhaseCore& core() const {
        switch (type) {
            case OscType::Analogique:
                return analog.phaseCore();
            case OscType::TableOnde:
                return table.phaseCore();
            case OscType::Fm:
                return fm.phaseCore();
            case OscType::Formant:
                return formant.phaseCore();
            case OscType::Bruit:
                return noise.phaseCore();
            case OscType::NumeriqueSale:
                return dirty.phaseCore();
            case OscType::Excitation:
                return excite.phaseCore();
            case OscType::Super:
                return superSaw.phaseCore();
            case OscType::Replieur:
                return folder.phaseCore();
            case OscType::DistorsionPhase:
                return phaseDist.phaseCore();
            case OscType::Additif:
                return additive.phaseCore();
            case OscType::Corde:
                return string.phaseCore();
            case OscType::Metal:
                return metal.phaseCore();
            case OscType::MachineCordes:
                return machine.phaseCore();
            case OscType::Historique:
                break;
        }
        return analog.phaseCore();
    }
    double phase() const {
        if (type == OscType::Historique)
            return morph.currentPhase();
        return core().phase;
    }
    double increment() const {
        if (type == OscType::Historique)
            return morph.step();
        return std::min(.45, frequency / rate);
    }
    double peek(double p) const {
        switch (type) {
            case OscType::Historique:
                return morph.peek(p);
            case OscType::Analogique:
                return analog.peek(p);
            case OscType::TableOnde:
                return table.peek(p);
            case OscType::Fm:
                return fm.peek(p);
            case OscType::NumeriqueSale:
                return dirty.peek(p);
            case OscType::Super:
                return superSaw.peek(p);
            case OscType::Replieur:
                return folder.peek(p);
            case OscType::DistorsionPhase:
                return phaseDist.peek(p);
            case OscType::Additif:
                return additive.peek(p);
            case OscType::MachineCordes:
                return machine.peek(p);
            default:
                return 0;
        }
    }
    void setPhase(double p) {
        switch (type) {
            case OscType::Historique:
                morph.setPhase(p);
                break;
            case OscType::Analogique:
                analog.setPhase(p);
                break;
            case OscType::TableOnde:
                table.setPhase(p);
                break;
            case OscType::Fm:
                fm.setPhase(p);
                break;
            case OscType::Formant:
                formant.setPhase(p);
                break;
            case OscType::NumeriqueSale:
                dirty.setPhase(p);
                break;
            case OscType::Super:
                superSaw.setPhase(p);
                break;
            case OscType::Replieur:
                folder.setPhase(p);
                break;
            case OscType::DistorsionPhase:
                phaseDist.setPhase(p);
                break;
            case OscType::Additif:
                additive.setPhase(p);
                break;
            case OscType::MachineCordes:
                machine.setPhase(p);
                break;
            default:
                break;
        }
    }
};
} // namespace anks
