/* Host sound engine: aux effects (snd_fx.cpp). Parameter structs = nw4r FxReverbHi::
   ReverbHiParam (0x2C bytes) and FxChorus::ChorusParam (0x14), native floats. */
#ifndef FE10_SND_FX_H
#define FE10_SND_FX_H
#include <algorithm>
#include <cstdint>
#include <vector>

namespace snd {

struct ReverbParam {
    float preDelayTime = 0.02f, fusedTime = 3.0f, coloration = 0.6f, damping = 0.4f, crossTalk = 0.1f, outGain = 1.0f;
    uint32_t earlyMode = 5;
    float preDelayTimeMax = 0.02f;
    uint32_t fusedMode = 0;
    float earlyGain = 0.0f, fusedGain = 1.0f;
};
static_assert(sizeof(ReverbParam) == 0x2C, "ReverbHiParam layout");

struct ChorusParam {
    float delayTime = 10.0f, depth = 0.5f, rate = 1.0f, feedback = 0.0f, outGain = 1.0f;
};
static_assert(sizeof(ChorusParam) == 0x14, "ChorusParam layout");

struct Reverb {
    ReverbParam prm;
    bool ready = false;
    std::vector<float> pre[2], comb[2][3], ap[2][2], lastAp[2];
    uint32_t preLen = 0, prePos = 0, combLen[3] = {}, combPos[3] = {}, apLen[2] = {}, apPos[2] = {};
    uint32_t lastApLen[2] = {}, lastApPos[2] = {};
    float combCoef[3] = {}, apCoef = 0, lpfCoef = 0, lastLpf[2] = {};
    void set(const ReverbParam& p);
    void process(float* stereo, int n);
};

struct Chorus {
    static constexpr int kSize = 0xC80;
    ChorusParam prm;
    bool ready = false;
    std::vector<float> line[2];
    int inPos = 0;
    double phase = 0;
    float delay = 0, depth = 0;
    void set(const ChorusParam& p);
    void process(float* stereo, int n);
};

}  // namespace snd
#endif
