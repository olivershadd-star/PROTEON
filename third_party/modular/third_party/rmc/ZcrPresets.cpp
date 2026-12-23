#include "ZcrPresets.h"
#include "ZcrRecipes.h"
#include <vector>
namespace mcr7 {
namespace {
using namespace PartialP;
using namespace Choices;
struct Editor {
    ToneData& tone;
    Editor& c(int id, int value) { tone.set(id, value); return *this; }
    Editor& p(int part, int id, int value) { tone.setP(part, id, value); return *this; }
    void amp(int p, const std::vector<int>& n) {
        this->p(p, AenvT1, n[0]).p(p, AenvL1, 1023).p(p, AenvT2, n[1]).p(p, AenvL2, n[2]);
        this->p(p, AenvT3, 0).p(p, AenvL3, n[2]).p(p, AenvT4, n[3]);
    }
    void filter(int p, bool vcf, int type, int cutoff, int resonance) {
        this->p(p, FltModel, vcf ? ModelVCF : ModelTVF);
        this->p(p, vcf ? VcfType : TvfType, type).p(p, Cutoff, cutoff).p(p, Reso, resonance);
        this->p(p, FltSlope, vcf ? Slope24 : Slope12);
    }
    void fenv(int p, const std::vector<int>& n) {
        this->p(p, FenvDepth, n[0]).p(p, FenvL0, 0).p(p, FenvT1, n[1]).p(p, FenvL1, 1023);
        this->p(p, FenvT2, n[2]).p(p, FenvL2, n[3]).p(p, FenvT3, 0).p(p, FenvL3, n[3]);
        this->p(p, FenvT4, n[4]).p(p, FenvL4, 0);
    }
};
int indexOf(const char* const* names, int count, const juce::String& text) {
    for (int i = 0; i < count; ++i)
        if (text.equalsIgnoreCase(names[i]))
            return i;
    return 0;
}
std::vector<int> numbers(const juce::String& text) {
    std::vector<int> result;
    for (const auto& token : juce::StringArray::fromTokens(text, ":", ""))
        result.push_back(token.getIntValue());
    return result;
}
bool commonToken(Editor& e, const juce::String& token, const juce::String& key, int value) {
    if (token == "mono")
        e.c(ToneP::MonoPoly, 0);
    else if (key == "uni")
        e.c(ToneP::UnisonSw, 1).c(ToneP::UnisonSize, value).c(ToneP::UnisonDetune, 14);
    else if (key == "porta")
        e.c(ToneP::PortaSw, 1).c(ToneP::PortaTime, value);
    else if (key == "s12") {
        const auto v = token.fromFirstOccurrenceOf("=", false, false);
        e.c(ToneP::Struct12, v == "sync" ? StructSync : v == "ring" ? StructRing
                                            : v == "xmod2" ? StructXmod2 : StructXmod);
    } else {
        const std::pair<const char*, int> map[] = {{"oct", ToneP::Octave},
            {"analog", ToneP::AnalogFeel}, {"ring12", ToneP::Ring12}, {"xmod12", ToneP::Xmod12}};
        for (const auto& [name, id] : map)
            if (key == name) {
                e.c(id, value);
                return true;
            }
        return key == "mfx"; // Source integration only: no effect engine imported.
    }
    return true;
}
int oscillator(Editor& e, int p, const juce::String& key, const juce::String& token) {
    const auto name = key.upToFirstOccurrenceOf(":", false, false);
    const auto arg = token.fromFirstOccurrenceOf(":", false, false);
    static const char* const va[] = {"saw", "sqr", "tri", "sin", "ramp", "juno"};
    static const char* const colors[] = {"white", "pink", "brown", "crackle", "metal"};
    static const char* const models[] = {"BELL", "GONG", "PLATE", "PIPE", "BAR", "CRACKED", "TIN", "ANVIL"};
    e.p(p, Switch, 1);
    for (int i = 0; i < 6; ++i)
        if (name == va[i]) {
            e.p(p, OscType, OscVA).p(p, VaWave, i).p(p, PulseWidth, 0);
            return OscVA;
        }
    if (name == "ss") {
        e.p(p, OscType, OscSuperSaw).p(p, SsawDetune, 70);
        return OscSuperSaw;
    }
    if (name == "noise") {
        e.p(p, OscType, OscNoise).p(p, NoiseColor, indexOf(colors, 5, arg));
        return OscNoise;
    }
    if (name == "wt") {
        e.p(p, OscType, OscWT).p(p, WtTable, indexOf(wavetableNames, kNumWavetables, arg));
        return OscWT;
    }
    if (name == "metal") {
        e.p(p, OscType, OscMetal).p(p, MetModel, indexOf(models, 8, arg));
        return OscMetal;
    }
    const int type = name == "fm" ? OscFM : name == "str" ? OscPluck : -1;
    if (type >= 0)
        e.p(p, OscType, type);
    return type;
}
void simpleToken(Editor& e, int p, const juce::String& key, int value) {
    const std::pair<const char*, int> fields[] = {{"c", Coarse}, {"f", Fine}, {"lvl", AmpLevel},
        {"pan", AmpPan}, {"pw", PulseWidth}, {"pwm", PwmDepth}, {"det", SsawDetune},
        {"vel", AmpVelSens}, {"kf", Keyfollow}, {"hpc", HpfCutoff}, {"i", FmIndex},
        {"fb", FmFeedback}, {"fe", FmEnvDepth}, {"fd", FmDecay}, {"pos", WtPos},
        {"wl", WtLfo}, {"we", WtEnv}, {"st", PlkStiff}, {"inh", MetInharm}};
    for (const auto& [name, id] : fields)
        if (key == name)
            e.p(p, id, value);
}
void filterToken(Editor& e, int p, const juce::String& key, const std::vector<int>& n) {
    const std::pair<const char*, int> tvf[] = {{"lpf", FLpf}, {"bpf", FBpf},
        {"hpf", FHpf}, {"comb", FComb}, {"form", FFormant}};
    const int cut = n.empty() ? 600 : n[0], res = n.size() < 2 ? 100 : n[1];
    for (const auto& [name, type] : tvf)
        if (key == name)
            e.filter(p, false, type, cut, res);
    const std::pair<const char*, int> vcf[] = {{"jp", VcfJP}, {"mf", VcfM}, {"vp", VcfP}};
    for (const auto& [name, type] : vcf)
        if (key == name)
            e.filter(p, true, type, cut, res);
    if (key == "nof")
        e.filter(p, false, FOff, 1023, 0);
}
void specialToken(Editor& e, int p, int osc, const juce::String& key, const juce::String& val,
                  const std::vector<int>& n) {
    const int value = n.empty() ? 0 : n[0];
    if (key == "r") {
        int best = 0;
        for (int i = 0; i < kNumFmRatios; ++i)
            if (std::abs(fmRatioValues[i] - val.getFloatValue())
                < std::abs(fmRatioValues[best] - val.getFloatValue()))
                best = i;
        e.p(p, FmRatio, best);
    }
    if (key == "br" || key == "dc")
        e.p(p, key == "br" ? (osc == OscMetal ? MetBright : PlkBright)
                            : (osc == OscMetal ? MetDecay : PlkDecay), value);
    if (key == "exc") {
        static const char* const names[] = {"noise", "click", "soft", "scrape"};
        e.p(p, PlkExcite, indexOf(names, 4, val));
    }
    if (key == "drv") {
        static const char* const names[] = {"off", "soft", "hard", "fold", "bit"};
        e.p(p, DriveType, indexOf(names, 5, val.upToFirstOccurrenceOf(":", false, false)));
        e.p(p, Drive, n.size() > 1 ? n[1] : 40);
    }
}
void envelopeToken(Editor& e, int p, const juce::String& key, const std::vector<int>& n) {
    if (key == "amp" && n.size() >= 4)
        e.amp(p, n);
    if (key == "env" && n.size() >= 5)
        e.fenv(p, n);
    if (key == "pe" && n.size() >= 2)
        e.p(p, PenvDepth, juce::jlimit(-12, 12, n[0])).p(p, PenvT2, n[1]);
    if ((key == "lfo" || key == "lfos") && n.size() >= 4) {
        e.p(p, L1Wave, n.size() > 4 ? n[4] : 1);
        e.p(p, key == "lfos" ? L1Note : L1Rate, n[0]);
        if (key == "lfos")
            e.p(p, L1Sync, 1);
        e.p(p, L1Pitch, n[1]).p(p, L1Filter, n[2]).p(p, L1Amp, n[3]);
    }
}
void token(Editor& e, int part, int& osc, const juce::String& text) {
    const auto key = text.upToFirstOccurrenceOf("=", false, false);
    const auto val = text.fromFirstOccurrenceOf("=", false, false);
    const auto n = numbers(val);
    if (commonToken(e, text, key, n.empty() ? 0 : n[0]) || part < 0)
        return;
    if (osc < 0) {
        osc = oscillator(e, part, key, text);
        if (osc >= 0)
            return;
        osc = OscVA;
    }
    simpleToken(e, part, key, n.empty() ? 0 : n[0]);
    filterToken(e, part, key, n);
    specialToken(e, part, osc, key, val, n);
    envelopeToken(e, part, key, n);
}
} // namespace
const char* zcrName(int index) { return zcr::recipes[juce::jlimit(0, 199, index)].name; }
const char* zcrCategory(int index) { return zcr::recipes[juce::jlimit(0, 199, index)].category; }
void loadZcrTone(ToneData& tone, int index) {
    tone.reset();
    Editor e{tone};
    const auto& recipe = zcr::recipes[juce::jlimit(0, 199, index)];
    const auto blocks = juce::StringArray::fromTokens(recipe.spec, "|", "");
    for (int b = 0; b < blocks.size() && b <= kNumPartials; ++b) {
        int osc = -1;
        for (const auto& text : juce::StringArray::fromTokens(blocks[b].trim(), " ", ""))
            if (text.isNotEmpty())
                token(e, b - 1, osc, text);
    }
}
} // namespace mcr7
