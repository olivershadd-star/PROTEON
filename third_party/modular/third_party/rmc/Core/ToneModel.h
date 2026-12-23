#pragma once
#include "Params.h"
#include <juce_audio_basics/juce_audio_basics.h>
namespace mcr7 {
constexpr int kToneVoices=1;
struct SampleData{juce::AudioBuffer<float>buffer;double sampleRate=48000;};
struct ToneData{
 ParamBlock<ToneP::Count>common;
 std::array<ParamBlock<PartialP::Count>,kNumPartials>partials;
 std::array<std::atomic<SampleData*>,kNumPartials>pcm{};
 void reset(){common.reset(toneDefs);for(int i=0;i<kNumPartials;++i){partials[i].reset(partialDefs);pcm[i]=nullptr;}partials[0].set(partialDefs,PartialP::Switch,1);}
 int getP(int p,int i)const{return partials[p].get(i);}
 void setP(int p,int i,int v){partials[p].set(partialDefs,i,v);}
 void set(int i,int v){common.set(toneDefs,i,v);}
};
struct Track{ToneData tone;};
}
