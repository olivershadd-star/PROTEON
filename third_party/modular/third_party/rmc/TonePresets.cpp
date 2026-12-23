#include "TonePresets.h"
namespace mcr7 {
namespace {
using namespace PartialP;using namespace Choices;
        struct Ed
        {
            ToneData& t;

            Ed& c (int param, int v) { t.set (param, v); return *this; }
            Ed& p (int partial, int param, int v) { t.setP (partial, param, v); return *this; }
            Ed& on (int partial) { return p (partial, Switch, 1); }

            Ed& va (int partial, int wave, int pw = 0)
            {
                on (partial);
                p (partial, OscType, OscVA); p (partial, VaWave, wave); p (partial, PulseWidth, pw);
                return *this;
            }

            Ed& amp (int partial, int a, int d, int s, int r)
            {
                p (partial, AenvT1, a); p (partial, AenvL1, 1023);
                p (partial, AenvT2, d); p (partial, AenvL2, s);
                p (partial, AenvT3, 0); p (partial, AenvL3, s);
                p (partial, AenvT4, r);
                return *this;
            }

            Ed& flt (int partial, int type, int cutoff, int reso, int slope = Slope12)
            {
                p (partial, FltModel, ModelTVF); p (partial, TvfType, type);
                p (partial, Cutoff, cutoff); p (partial, Reso, reso); p (partial, FltSlope, slope);
                return *this;
            }

            Ed& vcf (int partial, int type, int cutoff, int reso, int slope = Slope24)
            {
                p (partial, FltModel, ModelVCF); p (partial, VcfType, type);
                p (partial, Cutoff, cutoff); p (partial, Reso, reso); p (partial, FltSlope, slope);
                return *this;
            }

            Ed& fenv (int partial, int depth, int a, int d, int s, int r)
            {
                p (partial, FenvDepth, depth);
                p (partial, FenvL0, 0);   p (partial, FenvT1, a); p (partial, FenvL1, 1023);
                p (partial, FenvT2, d);   p (partial, FenvL2, s);
                p (partial, FenvT3, 0);   p (partial, FenvL3, s);
                p (partial, FenvT4, r);   p (partial, FenvL4, 0);
                return *this;
            }

            Ed& lfo1 (int partial, int wave, int rate, int pitch, int filter, int amp = 0)
            {
                p (partial, L1Wave, wave); p (partial, L1Rate, rate);
                p (partial, L1Pitch, pitch); p (partial, L1Filter, filter); p (partial, L1Amp, amp);
                return *this;
            }

            Ed& lfo1Sync (int partial, int wave, int note, int pitch, int filter, int amp = 0)
            {
                p (partial, L1Wave, wave); p (partial, L1Sync, 1); p (partial, L1Note, note);
                p (partial, L1Pitch, pitch); p (partial, L1Filter, filter); p (partial, L1Amp, amp);
                return *this;
            }

            Ed& steps (int partial, int note, int filter, int amp, std::initializer_list<int> values, int curve = 0)
            {
                p (partial, S1Len, (int) values.size()); p (partial, S1Note, note);
                p (partial, S1Filter, filter); p (partial, S1Amp, amp); p (partial, S1Curve, curve);
                int i = 0;
                for (int v : values) p (partial, S1V0 + i++, v);
                return *this;
            }
        };

}
const char*toneName(int index){static const char*names[]={"SUB BASS","SQUARE LEAD","WARM PAD","PLUCK","BELL","DARK DRONE"};return names[juce::jlimit(0,5,index)];}
void loadTone(ToneData&t,int index){t.reset();Ed e{t};switch(juce::jlimit(0,5,index)){
case 0:{
                e.c (ToneP::MonoPoly, 0).c (ToneP::Octave, -1);
                e.va (0, WSin).flt (0, FLpf, 700, 0).amp (0, 0, 600, 1023, 160);
                e.va (1, WTri).p (1, Coarse, 12).p (1, AmpLevel, 40).flt (1, FLpf, 600, 0).amp (1, 0, 600, 1023, 160);
            break;}
case 1:{
                e.va (0, WSqr, 40).p (0, PwmDepth, 40).p (0, L1Rate, 380).flt (0, FLpf, 760, 120).amp (0, 0, 500, 1023, 320);
            break;}
case 2:{
                e.c (ToneP::Level, 85);
                e.va (0, WSaw).vcf (0, VcfJP, 600, 120).lfo1 (0, LTri, 300, 0, 6).amp (0, 560, 600, 900, 640);
                e.va (1, WSqr, 50).p (1, PwmDepth, 60).p (1, Fine, 6).p (1, AmpLevel, 80).vcf (1, VcfJP, 600, 120).amp (1, 560, 600, 900, 640);
            break;}
case 3:{
                e.va (0, WSaw).flt (0, FLpf, 400, 300, Slope24).fenv (0, 48, 0, 260, 0, 160).amp (0, 0, 420, 0, 300);
                e.va (1, WSqr, 20).p (1, Coarse, 12).p (1, AmpLevel, 50).flt (1, FLpf, 400, 300).fenv (1, 40, 0, 200, 0, 160).amp (1, 0, 300, 0, 260);
            break;}
case 4:{
                e.c (ToneP::Struct12, StructRing).c (ToneP::Ring12, 100);
                e.va (0, WSin).amp (0, 0, 700, 0, 600);
                e.va (1, WSin).p (1, Coarse, 26).p (1, Fine, 10).flt (1, FOff, 1023, 0).amp (1, 0, 700, 0, 600);
                e.va (2, WSin).p (2, Coarse, 12).p (2, AmpLevel, 60).amp (2, 0, 800, 0, 700);
            break;}
case 5:{
                e.c (ToneP::Level, 85).c (ToneP::AnalogFeel, 80);
                e.va (0, WSaw).p (0, Coarse, -12).vcf (0, VcfM, 380, 500).lfo1 (0, LSin, 120, 0, 18).amp (0, 700, 600, 1023, 800);
                e.va (1, WSaw).p (1, Fine, 11).vcf (1, VcfM, 380, 500).lfo1 (1, LSin, 140, 0, 18).amp (1, 700, 600, 1023, 800);
                e.va (2, WSqr).p (2, Coarse, 7).p (2, AmpLevel, 50).flt (2, FLpf, 500, 0).amp (2, 800, 600, 1023, 800);
            break;}
}
t.set(ToneP::UnisonSw,0);t.set(ToneP::MonoPoly,1);t.set(ToneP::PortaSw,0);t.set(ToneP::BendRange,2);}
}
