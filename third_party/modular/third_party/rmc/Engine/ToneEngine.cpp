#include "ToneEngine.h"

namespace mcr7
{
    using namespace dsp;
    using namespace PartialP;

    static constexpr int kCtrlRate = 16; // mise a jour du pitch et du filtre toutes les 16 samples

    namespace
    {
        inline float tsec (int v) { return v <= 0 ? 0.0f : timeFrom1023 (v); }
    }

    void ToneEngine::prepare (double sampleRate, int capacity)
    {
        sr = sampleRate;
        voices.resize(size_t(juce::jlimit(1, 8, capacity)));
        // tables calculees ici (pas dans le thread audio)
        // Trial bank uses VA sources only; no wavetable bank allocation at prepare.
        dsp::fastSin (0.0);
        for (auto& v : voices)
            for (auto& st : v.p)
            {
                if (st.line.size() != 4096) st.line.assign (4096, 0.0f);
                if (st.comb.size() != 4096) st.comb.assign (4096, 0.0f);
            }
        kill();
    }

    int ToneEngine::unisonCount() const
    {
        return common[ToneP::UnisonSw] == 1
            ? juce::jmin(int(voices.size()), juce::jlimit(2, 8, common[ToneP::UnisonSize])) : 1;
    }

    // ------------------------------------------------------------------ parametres du bloc
    void ToneEngine::update (const Track& track, double bpm)
    {
        const auto& tone = track.tone;
        for (int i = 0; i < ToneP::Count; ++i)
            common[i] = tone.common.get (i);
        tempo = bpm;

        mono = common[ToneP::MonoPoly] == 0;
        const float lvl = (float) common[ToneP::Level] / 127.0f;
        levelGain = lvl * lvl * 0.3f;

        const bool porta = common[ToneP::PortaSw] == 1;
        const float pt = porta ? timeFrom1023 (common[ToneP::PortaTime]) * 0.5f : 0.0f;
        glideCoef = porta ? std::exp (-1.0f / juce::jmax (1.0f, pt * (float) sr)) : 0.0f;

        const int att = common[ToneP::AttackOfs] * 8, dec = common[ToneP::DecayOfs] * 8, rel = common[ToneP::ReleaseOfs] * 8;
        const int rateOfs = common[ToneP::LfoRateOfs] * 8;
        const float fsr = (float) sr;
        const double beatsPerSample = bpm / 60.0 / sr;

        for (int p = 0; p < kNumPartials; ++p)
        {
            auto& s = ps[(size_t) p];
            for (int i = 0; i < PartialP::Count; ++i)
                s.v[i] = tone.getP (p, i);
            s.pcm = tone.pcm[(size_t) p].load (std::memory_order_acquire);

            auto clampT = [] (int v) { return juce::jlimit (0, 1023, v); };

            // enveloppe d'ampli (L0 = L4 = 0)
            s.aL[0] = 0.0f;
            s.aL[1] = (float) s.v[AenvL1] / 1023.0f;
            s.aL[2] = (float) s.v[AenvL2] / 1023.0f;
            s.aL[3] = juce::jlimit (0.0f, 1.0f, (float) s.v[AenvL3] / 1023.0f + (float) common[ToneP::SustainOfs] / 63.0f);
            s.aL[4] = 0.0f;
            s.aT[0] = tsec (clampT (s.v[AenvT1] + att));
            s.aT[1] = tsec (clampT (s.v[AenvT2] + dec));
            s.aT[2] = tsec (clampT (s.v[AenvT3] + dec));
            s.aT[3] = tsec (clampT (s.v[AenvT4] + rel));

            for (int k = 0; k < 5; ++k) s.fL[k] = (float) s.v[FenvL0 + k] / 1023.0f;
            for (int k = 0; k < 4; ++k) s.fT[k] = tsec (s.v[FenvT1 + k]);
            for (int k = 0; k < 5; ++k) s.pL[k] = (float) s.v[PenvL0 + k] / 511.0f;
            for (int k = 0; k < 4; ++k) s.pT[k] = tsec (s.v[PenvT1 + k]);

            for (int k = 0; k < kStepLfoSteps; ++k)
            {
                s.steps1[k] = (float) s.v[S1V0 + k] / 72.0f;
                s.steps2[k] = (float) s.v[S2V0 + k] / 72.0f;
            }
            s.stepInc1 = (float) (beatsPerSample / noteValueToQuarters (s.v[S1Note]));
            s.stepInc2 = (float) (beatsPerSample / noteValueToQuarters (s.v[S2Note]));

            auto lfoHz = [&] (int base)
            {
                if (s.v[base + 1] == 1) // synchro tempo
                    return (float) ((bpm / 60.0) / noteValueToQuarters (s.v[base + 3]));
                return lfoHzFrom1023 (juce::jlimit (0, 1023, s.v[base + 2] + rateOfs));
            };
            s.lfoHz1 = lfoHz (L1Wave);
            s.lfoHz2 = lfoHz (L2Wave);
            s.delay1 = tsec (s.v[L1Delay]) * fsr;
            s.delay2 = tsec (s.v[L2Delay]) * fsr;
        }

        // les enveloppes des voix en cours suivent les reglages
        for (auto& v : voices)
        {
            if (! v.active) continue;
            for (int p = 0; p < kNumPartials; ++p)
            {
                auto& st = v.p[(size_t) p];
                const auto& s = ps[(size_t) p];
                st.aenv.set (s.aL, s.aT, fsr);
                st.fenv.set (s.fL, s.fT, fsr);
                st.penv.set (s.pL, s.pT, fsr);
            }
        }
    }

    // ------------------------------------------------------------------ voix
    ToneEngine::Voice* ToneEngine::freeVoice()
    {
        for (auto& v : voices)
            if (! v.active)
                return &v;

        Voice* best = nullptr;
        for (auto& v : voices)
            if (v.p[0].aenv.isReleasing() && (best == nullptr || v.age < best->age))
                best = &v;
        if (best != nullptr) return best;

        best = &voices[0];
        for (auto& v : voices)
            if (v.age < best->age)
                best = &v;
        return best;
    }

    void ToneEngine::startVoice (Voice& v, int note, int velocity, float detune, float pan, float gain, bool retrigger)
    {
        const bool wasActive = v.active;
        v.note = note;
        v.vel = velocity;
        v.age = ++ageCounter;
        v.target = (float) note;
        v.detune = detune;
        v.pan = pan;
        v.uniGain = gain;
        if (! wasActive || glideCoef <= 0.0f)
            v.pitch = (float) note;

        if (! retrigger && wasActive)
            return;

        const float fsr = (float) sr;
        bool any = false;
        for (int p = 0; p < kNumPartials; ++p)
        {
            auto& st = v.p[(size_t) p];
            const auto& s = ps[(size_t) p];
            const bool inRange = s.v[Switch] == 1
                              && note >= s.v[KeyLo] && note <= s.v[KeyHi]
                              && velocity >= s.v[VelLo] && velocity <= s.v[VelHi];
            const bool wasOn = st.on && wasActive;
            st.on = inRange;
            if (! inRange) continue;
            any = true;

            if (! wasOn)
            {
                st.osc.reset (0.0f);
                st.ssaw.reset (rng);
                st.tvf.reset();
                st.ladder.reset();
                st.hpf.reset();
                st.eq.lpLo=st.eq.lpHi=0.0f;
                st.raw = st.prevRaw = 0.0f;
                st.aenv.value = 0.0f;
            }
            st.lfo1Inc=st.lfo2Inc=0.0f;
            st.lfo1.reset (0.0f);
            st.lfo2.reset (0.0f);
            st.st1.phase = st.st2.phase = 0.0f;

            st.aenv.set (s.aL, s.aT, fsr);
            st.fenv.set (s.fL, s.fT, fsr);
            st.penv.set (s.pL, s.pT, fsr);
            // l'ampli repart de sa valeur actuelle (pas de clic quand on vole une voix)
            const float keep = st.aenv.value;
            st.aenv.noteOn();
            st.aenv.from = st.aenv.value = keep;
            st.fenv.noteOn();
            st.penv.noteOn();

            // nouvelles sources : depart de la note
            st.fmEnv = 1.0f;
            if (! wasOn) { st.fmC = st.fmM = 0.0; st.fmLast = 0.0f; st.wtPhase = 0.0; }
            if (s.v[OscType] == Choices::OscPluck)
            {
                if (! wasOn) { std::fill (st.line.begin(), st.line.end(), 0.0f); st.plkLp = st.plkApX = st.plkApY = 0.0f; }
                st.needExcite = true;   // la corde est pincee au premier sample (quand sa longueur est connue)
            }
            if (s.v[OscType] == Choices::OscMetal)
            {
                if (! wasOn) { st.mY1.fill (0.0f); st.mY2.fill (0.0f); }
                st.excLen = juce::jmax (1, (int) (0.004 * sr));
                st.excLeft = st.excLen;
            }
            if (! wasOn && s.v[FltModel] == Choices::ModelTVF && s.v[TvfType] == Choices::FComb)
            {
                std::fill (st.comb.begin(), st.comb.end(), 0.0f);
                st.combLp = 0.0f;
            }
            if (! wasOn) for (auto& f : st.fmt) f.reset();

            st.pcmDone = false;
            st.pcmPos = 0.0;
            if (s.pcm != nullptr)
                st.pcmPos = (double) s.v[PcmStart] / 1000.0 * (double) s.pcm->buffer.getNumSamples();
        }

        v.active = any;
        v.samples = 0;
        v.ctrl = 0;
        if (common[ToneP::AnalogFeel] > 0)
            v.drift = v.driftTarget = (rng.nextFloat() * 2.0f - 1.0f) * (float) common[ToneP::AnalogFeel] / 127.0f * 0.12f;
        else
            v.drift = v.driftTarget = 0.0f;
    }

    void ToneEngine::noteOn (int note, int velocity)
    {
        velocity = juce::jlimit (1, 127, velocity);
        const int n = unisonCount();
        const float detuneSemis = (float) common[ToneP::UnisonDetune] / 100.0f * 0.5f;
        const float spread = (float) common[ToneP::UnisonSpread] / 127.0f;
        const float gain = 1.0f / std::sqrt ((float) n);

        auto uni = [&] (int k, float& det, float& pan)
        {
            const float x = n > 1 ? (float) k / (float) (n - 1) * 2.0f - 1.0f : 0.0f;
            det = x * detuneSemis;
            pan = x * spread;
        };

        if (mono)
        {
            for (int i = 0; i < numHeld; ++i)
                if (held[(size_t) i] == note)
                {
                    for (int j = i; j < numHeld - 1; ++j) held[(size_t) j] = held[(size_t) j + 1];
                    --numHeld;
                    break;
                }
            if (numHeld < (int) held.size())
                held[(size_t) numHeld++] = note;

            for (int i = n; i < int(voices.size()); ++i)
                if (voices[(size_t) i].active)
                    for (auto& st : voices[(size_t) i].p) { st.aenv.noteOff(); st.fenv.noteOff(); st.penv.noteOff(); }

            const bool legato = voices[0].active && ! voices[0].p[0].aenv.isReleasing() && glideCoef > 0.0f;
            for (int k = 0; k < n; ++k)
            {
                float det, pan;
                uni (k, det, pan);
                startVoice (voices[(size_t) k], note, velocity, det, pan, gain, ! legato);
            }
            return;
        }

        for (int k = 0; k < n; ++k)
        {
            float det, pan;
            uni (k, det, pan);
            startVoice (*freeVoice(), note, velocity, det, pan, gain, true);
        }
    }

    void ToneEngine::noteOff (int note)
    {
        auto release = [] (Voice& v)
        {
            for (auto& st : v.p)
                if (st.on) { st.aenv.noteOff(); st.fenv.noteOff(); st.penv.noteOff(); }
        };

        if (mono)
        {
            for (int i = 0; i < numHeld; ++i)
                if (held[(size_t) i] == note)
                {
                    for (int j = i; j < numHeld - 1; ++j) held[(size_t) j] = held[(size_t) j + 1];
                    --numHeld;
                    break;
                }

            const int n = unisonCount();
            if (voices[0].active && voices[0].note == note)
            {
                for (int k = 0; k < n; ++k)
                {
                    auto& v = voices[(size_t) k];
                    if (numHeld > 0)
                    {
                        v.note = held[(size_t) numHeld - 1];
                        v.target = (float) v.note;
                        if (glideCoef <= 0.0f) v.pitch = v.target;
                    }
                    else
                        release (v);
                }
            }
            return;
        }

        for (auto& v : voices)
            if (v.active && v.note == note)
                release (v);
    }

    void ToneEngine::allNotesOff()
    {
        numHeld = 0;
        for (auto& v : voices)
            if (v.active)
                for (auto& st : v.p)
                    if (st.on) { st.aenv.noteOff(); st.fenv.noteOff(); st.penv.noteOff(); }
    }

    void ToneEngine::kill()
    {
        numHeld = 0;
        for (auto& v : voices)
        {
            v.active = false;
            for (auto& st : v.p) { st.on = false; st.aenv.seg = -1; st.aenv.value = 0.0f; }
        }
    }

    bool ToneEngine::isSilent() const
    {
        for (auto& v : voices)
            if (v.active) return false;
        return true;
    }

    // ------------------------------------------------------------------ controle (toutes les 16 samples)
    void ToneEngine::controlUpdate (Voice& v)
    {
        // derive analogique
        if (common[ToneP::AnalogFeel] > 0)
        {
            if (rng.nextInt (200) == 0)
                v.driftTarget = (rng.nextFloat() * 2.0f - 1.0f) * (float) common[ToneP::AnalogFeel] / 127.0f * 0.12f;
            v.drift += (v.driftTarget - v.drift) * 0.002f;
        }

        // ---- MATRIX CONTROL
        float mxPitch = 0, mxCut = 0, mxReso = 0, mxLevel = 1, mxPan = 0, mxPw = 0, mxLfoRate = 0,
              mxLfoPitch = 0, mxLfoFilter = 0, mxFenv = 0, mxXmod = 0, mxStep = 0;
        for (int m = 0; m < kMatrixSlots; ++m)
        {
            const int src = common[ToneP::Mx1Src + m * 3];
            const int dst = common[ToneP::Mx1Dst + m * 3];
            if (src == Choices::SrcOff || dst == Choices::DstOff) continue;

            float sv = 0.0f;
            switch (src)
            {
                case Choices::SrcVelocity:   sv = (float) v.vel / 127.0f; break;
                case Choices::SrcModWheel:   sv = ctrlModWheel; break;
                case Choices::SrcAftertouch: sv = ctrlAftertouch; break;
                case Choices::SrcCC74:       sv = ctrlCC74; break;
                case Choices::SrcKey:        sv = ((float) v.note - 60.0f) / 64.0f; break;
                case Choices::SrcBend:       sv = bend; break;
                default: break;
            }
            const float a = sv * (float) common[ToneP::Mx1Sens + m * 3] / 63.0f;
            switch (dst)
            {
                case Choices::DstPitch:      mxPitch += a * 12.0f; break;
                case Choices::DstCutoff:     mxCut += a * 4.0f; break;
                case Choices::DstReso:       mxReso += a * 0.5f; break;
                case Choices::DstLevel:      mxLevel *= juce::jmax (0.0f, 1.0f + a); break;
                case Choices::DstPan:        mxPan += a; break;
                case Choices::DstPw:         mxPw += a * 0.5f; break;
                case Choices::DstLfo1Rate:   mxLfoRate += a * 2.0f; break;
                case Choices::DstLfo1Pitch:  mxLfoPitch += a * 63.0f; break;
                case Choices::DstLfo1Filter: mxLfoFilter += a * 63.0f; break;
                case Choices::DstFenvDepth:  mxFenv += a * 63.0f; break;
                case Choices::DstXmod:       mxXmod += a; break;
                case Choices::DstStep1:      mxStep += a * 63.0f; break;
                default: break;
            }
        }

        const float velNorm = (float) v.vel / 127.0f;
        const float fsr = (float) sr;
        const float lfoPitchOfs = (float) common[ToneP::LfoPitchOfs];
        const float lfoFltOfs   = (float) common[ToneP::LfoFilterOfs];
        const float lfoAmpOfs   = (float) common[ToneP::LfoAmpOfs];

        for (int p = 0; p < kNumPartials; ++p)
        {
            auto& st = v.p[(size_t) p];
            if (! st.on) continue;
            const auto& s = ps[(size_t) p];
            const int* pv = s.v;

            // ---- pitch
            const float penvVel = 1.0f + (float) pv[PenvVelSens] / 63.0f * (velNorm - 0.5f) * 2.0f;
            const float lfoP = ((float) pv[L1Pitch] + lfoPitchOfs + mxLfoPitch) / 63.0f * st.v1
                             + (float) pv[L2Pitch] / 63.0f * st.v2;
            const float stepP = (float) pv[S1Pitch] / 63.0f * st.s1 + (float) pv[S2Pitch] / 63.0f * st.s2;

            const float semis = v.pitch + v.detune + v.drift
                              + 12.0f * (float) common[ToneP::Octave] + (float) common[ToneP::Coarse] + (float) common[ToneP::Fine] / 100.0f
                              + (float) pv[Coarse] + (float) pv[Fine] / 100.0f
                              + bend * (float) common[ToneP::BendRange]
                              + (float) pv[PenvDepth] * st.penv.value * juce::jmax (0.0f, penvVel)
                              + lfoP * 12.0f + stepP * 24.0f + mxPitch;

            st.inc = juce::jlimit (0.0f, 0.45f, midiToHz (semis) / fsr);
            if (s.pcm != nullptr)
                st.pcmInc = std::pow (2.0, (semis - (float) pv[PcmRoot]) / 12.0) * s.pcm->sampleRate / sr;

            // ---- largeur d'impulsion
            const float pwNorm = juce::jlimit (0.0f, 1.0f, (float) pv[PulseWidth] / 127.0f
                                                         + (float) pv[PwmDepth] / 127.0f * 0.5f * (st.v1 + 1.0f) * 0.9f + mxPw);
            st.pw = 0.5f + 0.45f * pwNorm;

            // ---- LFO (vitesse, avec la matrice)
            st.lfo1Inc = s.lfoHz1 * std::pow (2.0f, mxLfoRate) / fsr;
            st.lfo2Inc = s.lfoHz2 / fsr;

            // ---- filtre
            const float fenvVel = 1.0f + (float) pv[FenvVelSens] / 63.0f * (velNorm - 0.5f) * 2.0f;
            const float fenvOct = ((float) pv[FenvDepth] + (float) common[ToneP::FenvDepthOfs] + mxFenv) / 63.0f * 7.0f
                                * st.fenv.value * juce::jmax (0.0f, fenvVel);
            const float keyOct  = (float) pv[Keyfollow] / 100.0f * ((float) v.note - 60.0f) / 12.0f;
            const float lfoOct  = ((float) pv[L1Filter] + lfoFltOfs + mxLfoFilter) / 63.0f * 3.0f * st.v1
                                + (float) pv[L2Filter] / 63.0f * 3.0f * st.v2;
            const float stepOct = ((float) pv[S1Filter] + mxStep) / 63.0f * 4.0f * st.s1 + (float) pv[S2Filter] / 63.0f * 4.0f * st.s2;

            const float cut = (float) juce::jlimit (0, 1023, pv[Cutoff] + common[ToneP::CutoffOfs] * 8);
            const float fhz = cutoffHzFrom1023 (cut) * std::pow (2.0f, juce::jlimit (-10.0f, 10.0f, fenvOct + keyOct + lfoOct + stepOct + mxCut));
            const float r = juce::jlimit (0.0f, 1.0f, (float) juce::jlimit (0, 1023, pv[Reso] + common[ToneP::ResoOfs] * 8) / 1023.0f + mxReso);

            if (pv[FltModel] == Choices::ModelVCF)
            {
                static const float resoScale[] = { 0.92f, 1.0f, 0.85f };
                static const float drive[]     = { 1.3f, 1.8f, 1.0f };
                const int t = juce::jlimit (0, 2, pv[VcfType]);
                st.ladder.set (fhz, std::pow (r, 0.8f), fsr, resoScale[t], drive[t]);
            }
            else
                st.tvf.set (fhz, 0.5f + 18.0f * r * r, fsr);

            st.hpfOn = pv[HpfCutoff] > 0;
            if (st.hpfOn)
                st.hpf.set (cutoffHzFrom1023 ((float) pv[HpfCutoff]), 0.7071f, fsr);

            // TONE de la rangee SOUND : bascule graves / aigus
            const float tilt = (float) common[ToneP::ToneOfs] / 64.0f;
            st.eq.set ((float) pv[EqLow] - tilt * 8.0f, (float) pv[EqMid], (float) pv[EqHigh] + tilt * 10.0f, fsr);

            // ---- COMB / FORMANT (types de TVF ajoutes)
            if (pv[FltModel] == Choices::ModelTVF && pv[TvfType] == Choices::FComb)
            {
                st.combD = juce::jlimit (2.0f, 4090.0f, fsr / juce::jmax (12.0f, fhz));
                st.combFb = r * 0.97f;
            }
            else if (pv[FltModel] == Choices::ModelTVF && pv[TvfType] == Choices::FFormant)
            {
                // la coupure parcourt les voyelles A E I O U
                static const float vf[5][3] = { { 730, 1090, 2440 }, { 530, 1840, 2480 }, { 270, 2290, 3010 },
                                                { 570, 840, 2410 }, { 300, 870, 2240 } };
                const float vp = juce::jlimit (0.0f, 3.999f, std::log2 (juce::jmax (100.0f, fhz) / 100.0f) / std::log2 (80.0f) * 4.0f);
                const int v0 = (int) vp;
                const float vfr = vp - (float) v0;
                const float q = 4.0f + 22.0f * r;
                for (int k = 0; k < 3; ++k)
                    st.fmt[k].set (vf[v0][k] + vfr * (vf[v0 + 1][k] - vf[v0][k]), q, fsr);
                st.fmtNorm = 2.2f / q;   // le passe-bande amplifie de q au centre : on compense
            }

            // ---- nouvelles sources
            switch (pv[OscType])
            {
                case Choices::OscFM:
                    st.fmRatio = (double) fmRatioValues[juce::jlimit (0, kNumFmRatios - 1, pv[FmRatio])] * std::pow (2.0, pv[FmFine] / 1200.0);
                    st.fmIndex = (float) pv[FmIndex] / 127.0f * 8.0f;
                    st.fmFb = (float) pv[FmFeedback] / 127.0f * 1.3f;
                    st.fmEnvDepth = (float) pv[FmEnvDepth] / 127.0f * 10.0f;
                    st.fmEnvCoef = std::exp (-1.0f / (juce::jmax (0.002f, tsec (pv[FmDecay])) * fsr));
                    break;
                case Choices::OscWT:
                    st.wtPos = juce::jlimit (0.0f, 1.0f, (float) pv[WtPos] / 127.0f + (float) pv[WtLfo] / 63.0f * 0.5f * st.v1
                                                         + (float) pv[WtEnv] / 63.0f * st.fenv.value);
                    break;
                case Choices::OscPluck:
                {
                    st.plkApC = -(float) pv[PlkStiff] / 127.0f * 0.75f;
                    st.lineD = juce::jlimit (2.0f, 4090.0f, 1.0f / juce::jmax (1.0e-4f, st.inc) - 0.5f);
                    st.plkB = 0.06f + 0.92f * (float) pv[PlkBright] / 127.0f;
                    const float d = 1.0f - (float) pv[PlkDecay] / 127.0f;
                    st.plkG = 0.9995f - 0.06f * d * d;
                    break;
                }
                case Choices::OscMetal:
                {
                    static const float ratios[kNumMetalModels][8] = {
                        { 1.00f, 2.00f, 2.40f, 3.00f, 4.50f, 5.33f, 6.75f, 8.10f },   // BELL
                        { 1.00f, 1.52f, 2.00f, 2.61f, 3.15f, 3.97f, 4.70f, 5.88f },   // GONG
                        { 1.00f, 1.59f, 2.14f, 2.30f, 2.65f, 2.92f, 3.50f, 4.15f },   // PLATE
                        { 1.00f, 2.76f, 5.40f, 8.93f, 13.3f, 18.6f, 24.8f, 31.9f },   // PIPE
                        { 1.00f, 3.99f, 9.85f, 18.3f, 29.2f, 42.5f, 58.3f, 76.5f },   // BAR
                        { 1.00f, 1.13f, 1.97f, 2.31f, 3.07f, 3.71f, 4.43f, 5.79f },   // CRACKED
                        { 1.00f, 1.41f, 1.73f, 2.23f, 2.65f, 3.16f, 3.60f, 4.12f },   // TIN
                        { 1.00f, 2.83f, 3.71f, 5.17f, 6.62f, 7.95f, 9.12f, 11.4f },   // ANVIL
                    };
                    const int m = juce::jlimit (0, kNumMetalModels - 1, pv[MetModel]);
                    const float inh = (float) pv[MetInharm] / 127.0f;
                    const float bright = (float) pv[MetBright] / 127.0f;
                    const float tBase = 0.05f * std::pow (160.0f, (float) pv[MetDecay] / 127.0f);
                    const float f0 = st.inc * fsr;
                    int n = 0;
                    for (int k = 0; k < 8; ++k)
                    {
                        const float rk = std::pow (ratios[m][k], 1.0f + inh * 0.12f) * (1.0f + inh * 0.012f * (float) ((k % 3) - 1));
                        const float f = f0 * rk;
                        if (f > 0.45f * fsr) break;
                        const float w = juce::MathConstants<float>::twoPi * f / fsr;
                        const float tk = tBase / (1.0f + (float) k * (1.3f - bright));
                        const float rr = std::exp (-6.9f / (juce::jmax (0.005f, tk) * fsr));
                        st.mA1[(size_t) n] = 2.0f * rr * std::cos (w);
                        st.mA2[(size_t) n] = -rr * rr;
                        st.mG[(size_t) n] = std::pow (0.3f + 0.65f * bright, (float) k) * std::sin (w);
                        ++n;
                    }
                    st.nModes = n;
                    break;
                }
                default: break;
            }

            // ---- saturation (avant le filtre)
            st.driveGain = 1.0f + (float) juce::jlimit (0, 127, pv[Drive] + common[ToneP::DriveOfs]) / 127.0f * 24.0f;

            // ---- XMOD (profondeur de la paire)
            const bool second = (p & 1) == 1;
            const int pairStruct = common[p < 2 ? ToneP::Struct12 : ToneP::Struct34];
            const int xdepth = common[p < 2 ? ToneP::Xmod12 : ToneP::Xmod34];
            st.xmod = (pairStruct == Choices::StructXmod && second) || pairStruct == Choices::StructXmod2
                    ? juce::jmax (0.0f, (float) xdepth / 127.0f + mxXmod) * 3.0f : 0.0f;

            // ---- ampli
            const float sens = (float) pv[AmpVelSens] / 63.0f;
            float velGain = sens >= 0.0f ? 1.0f - sens * (1.0f - velNorm) : 1.0f + sens * velNorm;
            velGain = juce::jlimit (0.0f, 1.0f, velGain);
            const float pl = (float) pv[AmpLevel] / 127.0f;
            const float g = levelGain * pl * pl * juce::Decibels::decibelsToGain ((float) pv[OscGain]) * velGain * v.uniGain * mxLevel;

            st.amp1 = juce::jlimit (-1.0f, 1.0f, ((float) pv[L1Amp] + lfoAmpOfs) / 63.0f);
            st.ampStep = (float) pv[S1Amp] / 63.0f;

            float pan = ((float) common[ToneP::Pan] + (float) pv[AmpPan]) / 64.0f + v.pan + mxPan
                      + (float) pv[L1Pan] / 63.0f * st.v1 + (float) pv[L2Pan] / 63.0f * st.v2
                      + (float) pv[S1Pan] / 63.0f * st.s1 + (float) pv[S2Pan] / 63.0f * st.s2;
            pan = juce::jlimit (-1.0f, 1.0f, pan);
            const float angle = (pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
            st.gainL = g * std::cos (angle) * 1.4142f;
            st.gainR = g * std::sin (angle) * 1.4142f;
        }
    }

    // ------------------------------------------------------------------ rendu
    void ToneEngine::render (float* L, float* R, int start, int n)
    {
        const int s12 = common[ToneP::Struct12], s34 = common[ToneP::Struct34];
        const float ring12 = (float) common[ToneP::Ring12] / 127.0f, ring34 = (float) common[ToneP::Ring34] / 127.0f;

        for (auto& v : voices)
        {
            if (! v.active)
                continue;

            for (int i = start; i < start + n; ++i)
            {
                // modulateurs (chaque sample)
                for (int p = 0; p < kNumPartials; ++p)
                {
                    auto& st = v.p[(size_t) p];
                    if (! st.on) continue;
                    const auto& s = ps[(size_t) p];
                    const float d1 = s.delay1 > 0.0f ? juce::jmin (1.0f, (float) v.samples / s.delay1) : 1.0f;
                    const float d2 = s.delay2 > 0.0f ? juce::jmin (1.0f, (float) v.samples / s.delay2) : 1.0f;
                    st.v1 = st.lfo1.process (s.v[L1Wave], st.lfo1Inc) * d1;
                    st.v2 = st.lfo2.process (s.v[L2Wave], st.lfo2Inc) * d2;
                    st.s1 = st.st1.process (s.steps1, juce::jmax (1, s.v[S1Len]), s.v[S1Curve] == 1, s.stepInc1);
                    st.s2 = st.st2.process (s.steps2, juce::jmax (1, s.v[S2Len]), s.v[S2Curve] == 1, s.stepInc2);
                    st.fenv.process();
                    st.penv.process();
                }

                v.pitch = glideCoef > 0.0f ? v.target + (v.pitch - v.target) * glideCoef : v.target;
                ++v.samples;

                if (v.ctrl-- <= 0)
                {
                    controlUpdate (v);
                    v.ctrl = kCtrlRate;
                }

                // oscillateurs, dans l'ordre des paires (STRUCTURE)
                bool wrapped[kNumPartials] {};
                for (int p = 0; p < kNumPartials; ++p)
                {
                    auto& st = v.p[(size_t) p];
                    if (! st.on) { st.raw = 0.0f; continue; }
                    const auto& s = ps[(size_t) p];

                    const bool second = (p & 1) == 1;
                    const int pairStruct = p < 2 ? s12 : s34;
                    auto& first = v.p[(size_t) (p & ~1)];
                    auto& other = v.p[(size_t) (p | 1)];

                    float inc = st.inc;
                    if (second && first.on && st.xmod > 0.0f)
                        inc = std::abs (inc * (1.0f + st.xmod * first.raw));
                    else if (! second && pairStruct == Choices::StructXmod2 && other.on && st.xmod > 0.0f)
                        inc = std::abs (inc * (1.0f + st.xmod * other.raw));
                    inc = juce::jmin (inc, 0.45f);

                    if (second && pairStruct == Choices::StructSync && first.on && wrapped[p & ~1])
                        st.osc.phase = 0.0f;

                    float x = 0.0f;
                    switch (s.v[OscType])
                    {
                        case Choices::OscVA:
                        {
                            const float before = st.osc.phase;
                            x = st.osc.process (s.v[VaWave], inc, st.pw);
                            wrapped[p] = st.osc.phase < before;
                            break;
                        }
                        case Choices::OscSuperSaw:
                            x = st.ssaw.process (inc, (float) s.v[SsawDetune] / 127.0f);
                            break;
                        case Choices::OscNoise:
                        {
                            const float w = rng.nextFloat() * 2.0f - 1.0f;
                            switch (s.v[NoiseColor])
                            {
                                case Choices::NoisePink:
                                    st.pk0 = 0.99765f * st.pk0 + w * 0.0990460f;
                                    st.pk1 = 0.96300f * st.pk1 + w * 0.2965164f;
                                    st.pk2 = 0.57000f * st.pk2 + w * 1.0526913f;
                                    x = (st.pk0 + st.pk1 + st.pk2 + w * 0.1848f) * 0.3f;
                                    break;
                                case Choices::NoiseBrown:
                                    st.brown = (st.brown + 0.02f * w) / 1.02f;
                                    x = st.brown * 3.5f;
                                    break;
                                case Choices::NoiseCrackle:
                                    if (rng.nextFloat() < 0.0015f + inc * 0.05f) st.crackle = rng.nextFloat() * 2.0f - 1.0f;
                                    st.crackle *= 0.93f;
                                    x = st.crackle * 1.5f;
                                    break;
                                case Choices::NoiseMetal:
                                {
                                    // 6 carres inharmoniques (facon cymbale 808), qui suivent la hauteur
                                    static const double mr[6] = { 1.0, 1.4471, 1.6170, 1.9265, 2.5028, 2.6637 };
                                    float sum = 0.0f;
                                    for (int k = 0; k < 6; ++k)
                                    {
                                        st.metPh[(size_t) k] += (double) inc * mr[k];
                                        st.metPh[(size_t) k] -= std::floor (st.metPh[(size_t) k]);
                                        sum += st.metPh[(size_t) k] < 0.5 ? 1.0f : -1.0f;
                                    }
                                    x = sum / 6.0f;
                                    break;
                                }
                                default: x = w; break;
                            }
                            break;
                        }
                        case Choices::OscFM:
                        {
                            const float m = dsp::fastSin (st.fmM + (double) (st.fmFb * st.fmLast * 0.159f));
                            st.fmLast = m;
                            const float idx = st.fmIndex + st.fmEnvDepth * st.fmEnv;
                            st.fmEnv *= st.fmEnvCoef;
                            x = dsp::fastSin (st.fmC + (double) (idx * m * 0.159f));
                            const double before = st.fmC;
                            st.fmC += inc;
                            st.fmM += (double) inc * st.fmRatio;
                            st.fmC -= std::floor (st.fmC);
                            st.fmM -= std::floor (st.fmM);
                            wrapped[p] = st.fmC < before;
                            break;
                        }
                        case Choices::OscWT:
                        {
                            x = dsp::WavetableBank::get().read (s.v[WtTable], st.wtPos, st.wtPhase, inc);
                            const double before = st.wtPhase;
                            st.wtPhase += inc;
                            st.wtPhase -= std::floor (st.wtPhase);
                            wrapped[p] = st.wtPhase < before;
                            break;
                        }
                        case Choices::OscPluck:
                        {
                            auto& ln = st.line;
                            const int mask = 4095;
                            if (st.needExcite)
                            {
                                // pince la corde : remplit une periode avec l'excitation choisie
                                st.needExcite = false;
                                const int L = juce::jlimit (2, 4090, (int) st.lineD);
                                float soft = 0.0f, mean = 0.0f;
                                for (int k = 0; k < L; ++k)
                                {
                                    const float nz = rng.nextFloat() * 2.0f - 1.0f;
                                    float e;
                                    switch (s.v[PlkExcite])
                                    {
                                        case 1:  e = nz * std::exp (-(float) k * 12.0f / (float) L); break;     // CLICK
                                        case 2:  soft += 0.2f * (nz - soft); e = soft * 2.5f; break;          // SOFT
                                        case 3:  e = nz * 0.6f; break;                                         // SCRAPE
                                        default: e = nz; break;                                                // NOISE
                                    }
                                    ln[(size_t) ((st.lineW - L + k) & mask)] += e * 0.9f;
                                    mean += e;
                                }
                                mean /= (float) L;
                                for (int k = 0; k < L; ++k) ln[(size_t) ((st.lineW - L + k) & mask)] -= mean * 0.9f;
                            }
                            const float rp = (float) st.lineW - st.lineD;
                            const float fl = std::floor (rp);
                            const int i0 = ((int) fl) & mask;
                            const float fr = rp - fl;
                            float y = ln[(size_t) i0] + fr * (ln[(size_t) ((i0 + 1) & mask)] - ln[(size_t) i0]);
                            if (st.plkApC != 0.0f)
                            {
                                // raideur : passe-tout dans la boucle (harmoniques legerement faussees)
                                const float ap = st.plkApC * y + st.plkApX - st.plkApC * st.plkApY;
                                st.plkApX = y; st.plkApY = ap; y = ap;
                            }
                            st.plkLp += st.plkB * (y - st.plkLp);
                            float fb = st.plkLp * st.plkG;
                            if (s.v[PlkExcite] == 3) fb += (rng.nextFloat() * 2.0f - 1.0f) * 0.012f;   // SCRAPE : frottement continu
                            ln[(size_t) st.lineW] = fb;
                            st.lineW = (st.lineW + 1) & mask;
                            x = y * 5.0f;
                            break;
                        }
                        case Choices::OscMetal:
                        {
                            float exc = 0.0f;
                            if (st.excLeft > 0)
                            {
                                exc = (st.excLeft == st.excLen ? 1.0f : 0.0f)
                                    + (rng.nextFloat() * 2.0f - 1.0f) * 0.2f * (float) st.excLeft / (float) st.excLen;
                                --st.excLeft;
                            }
                            float sum = 0.0f;
                            for (int k = 0; k < st.nModes; ++k)
                            {
                                const float y = st.mA1[(size_t) k] * st.mY1[(size_t) k] + st.mA2[(size_t) k] * st.mY2[(size_t) k]
                                              + exc * st.mG[(size_t) k];
                                st.mY2[(size_t) k] = st.mY1[(size_t) k];
                                st.mY1[(size_t) k] = y;
                                sum += y;
                            }
                            x = sum * 1.2f;
                            break;
                        }
                        case Choices::OscPCM:
                        {
                            if (s.pcm == nullptr || st.pcmDone) { x = 0.0f; break; }
                            const auto& b = s.pcm->buffer;
                            const int len = b.getNumSamples();
                            int idx = (int) st.pcmPos;
                            if (idx >= len - 1)
                            {
                                if (s.v[PcmLoop] == 1 && len > 2)
                                {
                                    st.pcmPos = juce::jmin ((double) s.v[PcmStart] / 1000.0 * (double) len, (double) len - 2.0);
                                    idx = (int) st.pcmPos;
                                    wrapped[p] = true;
                                }
                                else { st.pcmDone = true; x = 0.0f; break; }
                            }
                            const float fr = (float) (st.pcmPos - idx);
                            const float* d0 = b.getReadPointer (0);
                            x = d0[idx] + fr * (d0[idx + 1] - d0[idx]);
                            if (b.getNumChannels() > 1)
                            {
                                const float* d1 = b.getReadPointer (1);
                                x = 0.5f * (x + d1[idx] + fr * (d1[idx + 1] - d1[idx]));
                            }
                            st.pcmPos += st.pcmInc * (st.inc > 0.0f ? inc / st.inc : 1.0f);
                            x *= 2.0f;   // un sample est en general moins fort qu'un oscillateur
                            break;
                        }
                        default:
                            if (common[ToneP::DriveOfs] > 0)   // DRIVE de la rangee SOUND : saturation douce
                                x = std::tanh (x * st.driveGain) / std::tanh (st.driveGain);
                            break;
                    }
                    st.prevRaw = st.raw;
                    st.raw = x;
                }

                // filtres, amplis, sortie
                bool anyAlive = false;
                for (int p = 0; p < kNumPartials; ++p)
                {
                    auto& st = v.p[(size_t) p];
                    if (! st.on) continue;
                    const auto& s = ps[(size_t) p];

                    float x = st.raw;
                    const bool second = (p & 1) == 1;
                    const int pairStruct = p < 2 ? s12 : s34;
                    const auto& first = v.p[(size_t) (p & ~1)];
                    if (second && pairStruct == Choices::StructRing && first.on)
                    {
                        const float ring = p < 2 ? ring12 : ring34;
                        x = first.raw * x * ring + x * (1.0f - ring);
                    }

                    // saturation avant le filtre
                    switch (s.v[DriveType])
                    {
                        case Choices::DriveSoft: x = std::tanh (x * st.driveGain) * 0.8f; break;
                        case Choices::DriveHard: x = juce::jlimit (-1.0f, 1.0f, x * st.driveGain) * 0.75f; break;
                        case Choices::DriveFold: x = std::sin (x * st.driveGain * juce::MathConstants<float>::halfPi) * 0.8f; break;
                        case Choices::DriveBit:
                        {
                            const float levels = std::pow (2.0f, 12.0f - (float) s.v[Drive] / 127.0f * 10.5f);
                            x = std::round (juce::jlimit (-1.0f, 1.0f, x * (1.0f + st.driveGain * 0.1f)) * levels) / levels;
                            break;
                        }
                        default: break;
                    }

                    if (st.hpfOn)
                    {
                        float lp, bp, hp;
                        st.hpf.process (x, lp, bp, hp);
                        x = hp;
                    }

                    if (s.v[FltModel] == Choices::ModelVCF)
                        x = st.ladder.process (x, s.v[FltSlope]);
                    else if (s.v[TvfType] == Choices::FComb)
                    {
                        // COMB : retard accorde sur la coupure, la resonance regle le retour
                        auto& cb = st.comb;
                        const float rp = (float) st.combW - st.combD;
                        const float fl = std::floor (rp);
                        const int i0 = ((int) fl) & 4095;
                        const float fr = rp - fl;
                        const float y = cb[(size_t) i0] + fr * (cb[(size_t) ((i0 + 1) & 4095)] - cb[(size_t) i0]);
                        st.combLp += 0.6f * (y - st.combLp);
                        const float w = x + st.combFb * st.combLp;
                        cb[(size_t) st.combW] = w;
                        st.combW = (st.combW + 1) & 4095;
                        x = w * (1.0f - 0.55f * st.combFb);
                    }
                    else if (s.v[TvfType] == Choices::FFormant)
                    {
                        // FORMANT : 3 passe-bandes aux formants d'une voyelle
                        static const float fg[3] = { 1.0f, 0.7f, 0.4f };
                        float sum = 0.0f;
                        for (int k = 0; k < 3; ++k)
                        {
                            float lp, bp, hp;
                            st.fmt[k].process (x, lp, bp, hp);
                            sum += bp * fg[k];
                        }
                        x = sum * st.fmtNorm;
                    }
                    else
                        x = st.tvf.process (s.v[TvfType], s.v[FltSlope] > 0, x);

                    x = st.eq.process (x);

                    const float e = st.aenv.process();
                    float a = e * e;
                    if (st.amp1 != 0.0f)
                        a *= juce::jmax (0.0f, 1.0f - std::abs (st.amp1) * (1.0f - (st.amp1 > 0.0f ? st.v1 : -st.v1)) * 0.5f);
                    if (st.ampStep != 0.0f)
                        a *= juce::jmax (0.0f, 1.0f - std::abs (st.ampStep) * (1.0f - (st.ampStep > 0.0f ? st.s1 : -st.s1)) * 0.5f);

                    L[i] += x * a * st.gainL;
                    R[i] += x * a * st.gainR;

                    if (! st.aenv.finished()) anyAlive = true;
                }

                if (! anyAlive)
                {
                    v.active = false;
                    break;
                }
            }
        }
    }
}

