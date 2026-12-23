// Derived from Chris Johnson / Airwindows, MIT. See third_party/airwindows/LICENSE.
// Pinned Kick sources retained verbatim in reference/. Native double DSP, no VST host.
#pragma once
#include <cmath>
#include <cstdint>
#include <array>
#include <vector>
#include <memory>
#include <algorithm>
namespace anks::air {
// Generation-tagged delay memory: no buffer clearing or allocation on Note On.
template <class T, size_t N> class Ring {
    std::vector<T> d = std::vector<T>(N);
    std::vector<uint32_t> stamp = std::vector<uint32_t>(N);
    uint32_t epoch = 1;

public:
    void clear() {
        if (++epoch == 0) {
            std::fill(stamp.begin(), stamp.end(), 0);
            epoch = 1;
        }
    }
    T& operator[](size_t i) {
        i %= N;
        if (stamp[i] != epoch) {
            d[i] = 0;
            stamp[i] = epoch;
        }
        return d[i];
    }
};
class PurestDrive {

    uint32_t fpdL;
    uint32_t fpdR;
    //default stuff

    double previousSampleL;
    double previousSampleR;

    float A;
    float B;
    float C;
    float D;
    float E; //parameters. Always 0-1, and we scale/alter them elsewhere.

    double sampleRate = 48000;
    double getSampleRate() const { return sampleRate; }

public:
    PurestDrive() { reset(); }
    void reset() {
        A = 0.0;

        previousSampleL = 0.0;
        previousSampleR = 0.0;

        fpdL = 0x9e3779b9u;
        fpdR = 0x1234567u;
        //this is reset: values being initialized only once. Startup values, whatever they are.
    }
    void prepare(double sr) {
        sampleRate = sr;
        reset();
    }
    void set(int n, double v) {
        switch (n) {
            case 0:
                A = float(v);
                break;
        }
    }
    void process(double** inputs, double** outputs, int sampleFrames) {
        double* in1 = inputs[0];
        double* in2 = inputs[1];
        double* out1 = outputs[0];
        double* out2 = outputs[1];

        double intensity = A;
        double drySampleL;
        double drySampleR;
        double inputSampleL;
        double inputSampleR;
        double apply;

        while (--sampleFrames >= 0) {
            inputSampleL = *in1;
            inputSampleR = *in2;
            if (fabs(inputSampleL) < 1.18e-23)
                inputSampleL = fpdL * 1.18e-17;
            if (fabs(inputSampleR) < 1.18e-23)
                inputSampleR = fpdR * 1.18e-17;
            drySampleL = inputSampleL;
            drySampleR = inputSampleR;

            inputSampleL = sin(inputSampleL);
            //basic distortion factor
            apply = (fabs(previousSampleL + inputSampleL) / 2.0) * intensity;
            //saturate less if previous sample was undistorted and low level, or if it was
            //inverse polarity. Lets through highs and brightness more.
            inputSampleL = (drySampleL * (1.0 - apply)) + (inputSampleL * apply);
            //dry-wet control for intensity also has FM modulation to clean up highs
            previousSampleL = sin(drySampleL);
            //apply the sine while storing previous sample

            inputSampleR = sin(inputSampleR);
            //basic distortion factor
            apply = (fabs(previousSampleR + inputSampleR) / 2.0) * intensity;
            //saturate less if previous sample was undistorted and low level, or if it was
            //inverse polarity. Lets through highs and brightness more.
            inputSampleR = (drySampleR * (1.0 - apply)) + (inputSampleR * apply);
            //dry-wet control for intensity also has FM modulation to clean up highs
            previousSampleR = sin(drySampleR);
            //apply the sine while storing previous sample

            //begin 64 bit stereo floating point dither
            //int expon; frexp((double)inputSampleL, &expon);
            fpdL ^= fpdL << 13;
            fpdL ^= fpdL >> 17;
            fpdL ^= fpdL << 5;
            //inputSampleL += ((double(fpdL)-uint32_t(0x7fffffff)) * 1.1e-44l * pow(2,expon+62));
            //frexp((double)inputSampleR, &expon);
            fpdR ^= fpdR << 13;
            fpdR ^= fpdR >> 17;
            fpdR ^= fpdR << 5;
            //inputSampleR += ((double(fpdR)-uint32_t(0x7fffffff)) * 1.1e-44l * pow(2,expon+62));
            //end 64 bit stereo floating point dither

            *out1 = inputSampleL;
            *out2 = inputSampleR;

            *in1++;
            *in2++;
            *out1++;
            *out2++;
        }
    }
};
class Mackity {

    double iirSampleAL;
    double iirSampleBL;
    double iirSampleAR;
    double iirSampleBR;
    double biquadA[15];
    double biquadB[15];

    uint32_t fpdL;
    uint32_t fpdR;
    //default stuff

    float A;
    float B;

    double sampleRate = 48000;
    double getSampleRate() const { return sampleRate; }

public:
    Mackity() { reset(); }
    void reset() {
        A = 0.1;
        B = 1.0;

        iirSampleAL = 0.0;
        iirSampleBL = 0.0;
        iirSampleAR = 0.0;
        iirSampleBR = 0.0;
        for (int x = 0; x < 15; x++) {
            biquadA[x] = 0.0;
            biquadB[x] = 0.0;
        }

        fpdL = 0x9e3779b9u;
        fpdR = 0x1234567u;
        //this is reset: values being initialized only once. Startup values, whatever they are.
    }
    void prepare(double sr) {
        sampleRate = sr;
        reset();
    }
    void set(int n, double v) {
        switch (n) {
            case 0:
                A = float(v);
                break;
            case 1:
                B = float(v);
                break;
        }
    }
    void process(double** inputs, double** outputs, int sampleFrames) {
        double* in1 = inputs[0];
        double* in2 = inputs[1];
        double* out1 = outputs[0];
        double* out2 = outputs[1];

        double overallscale = 1.0;
        overallscale /= 44100.0;
        overallscale *= getSampleRate();

        double inTrim = A * 10.0;
        double outPad = B;
        inTrim *= inTrim;

        double iirAmountA = 0.001860867 / overallscale;
        double iirAmountB = 0.000287496 / overallscale;

        biquadB[0] = biquadA[0] = 19160.0 / getSampleRate();
        biquadA[1] = 0.431684981684982;
        biquadB[1] = 1.1582298;

        double K = tan(M_PI * biquadA[0]); //lowpass
        double norm = 1.0 / (1.0 + K / biquadA[1] + K * K);
        biquadA[2] = K * K * norm;
        biquadA[3] = 2.0 * biquadA[2];
        biquadA[4] = biquadA[2];
        biquadA[5] = 2.0 * (K * K - 1.0) * norm;
        biquadA[6] = (1.0 - K / biquadA[1] + K * K) * norm;

        K = tan(M_PI * biquadB[0]);
        norm = 1.0 / (1.0 + K / biquadB[1] + K * K);
        biquadB[2] = K * K * norm;
        biquadB[3] = 2.0 * biquadB[2];
        biquadB[4] = biquadB[2];
        biquadB[5] = 2.0 * (K * K - 1.0) * norm;
        biquadB[6] = (1.0 - K / biquadB[1] + K * K) * norm;

        while (--sampleFrames >= 0) {
            double inputSampleL = *in1;
            double inputSampleR = *in2;
            if (fabs(inputSampleL) < 1.18e-23)
                inputSampleL = fpdL * 1.18e-17;
            if (fabs(inputSampleR) < 1.18e-23)
                inputSampleR = fpdR * 1.18e-17;

            if (fabs(iirSampleAL) < 1.18e-37)
                iirSampleAL = 0.0;
            iirSampleAL = (iirSampleAL * (1.0 - iirAmountA)) + (inputSampleL * iirAmountA);
            inputSampleL -= iirSampleAL;
            if (fabs(iirSampleAR) < 1.18e-37)
                iirSampleAR = 0.0;
            iirSampleAR = (iirSampleAR * (1.0 - iirAmountA)) + (inputSampleR * iirAmountA);
            inputSampleR -= iirSampleAR;

            if (inTrim != 1.0) {
                inputSampleL *= inTrim;
                inputSampleR *= inTrim;
            }

            double outSampleL = biquadA[2] * inputSampleL + biquadA[3] * biquadA[7] +
                                biquadA[4] * biquadA[8] - biquadA[5] * biquadA[9] - biquadA[6] * biquadA[10];
            biquadA[8] = biquadA[7];
            biquadA[7] = inputSampleL;
            inputSampleL = outSampleL;
            biquadA[10] = biquadA[9];
            biquadA[9] = inputSampleL; //DF1 left

            double outSampleR = biquadA[2] * inputSampleR + biquadA[3] * biquadA[11] +
                                biquadA[4] * biquadA[12] - biquadA[5] * biquadA[13] -
                                biquadA[6] * biquadA[14];
            biquadA[12] = biquadA[11];
            biquadA[11] = inputSampleR;
            inputSampleR = outSampleR;
            biquadA[14] = biquadA[13];
            biquadA[13] = inputSampleR; //DF1 right

            if (inputSampleL > 1.0)
                inputSampleL = 1.0;
            if (inputSampleL < -1.0)
                inputSampleL = -1.0;
            inputSampleL -= pow(inputSampleL, 5) * 0.1768;
            if (inputSampleR > 1.0)
                inputSampleR = 1.0;
            if (inputSampleR < -1.0)
                inputSampleR = -1.0;
            inputSampleR -= pow(inputSampleR, 5) * 0.1768;

            outSampleL = biquadB[2] * inputSampleL + biquadB[3] * biquadB[7] + biquadB[4] * biquadB[8] -
                         biquadB[5] * biquadB[9] - biquadB[6] * biquadB[10];
            biquadB[8] = biquadB[7];
            biquadB[7] = inputSampleL;
            inputSampleL = outSampleL;
            biquadB[10] = biquadB[9];
            biquadB[9] = inputSampleL; //DF1 left

            outSampleR = biquadB[2] * inputSampleR + biquadB[3] * biquadB[11] + biquadB[4] * biquadB[12] -
                         biquadB[5] * biquadB[13] - biquadB[6] * biquadB[14];
            biquadB[12] = biquadB[11];
            biquadB[11] = inputSampleR;
            inputSampleR = outSampleR;
            biquadB[14] = biquadB[13];
            biquadB[13] = inputSampleR; //DF1 right

            if (fabs(iirSampleBL) < 1.18e-37)
                iirSampleBL = 0.0;
            iirSampleBL = (iirSampleBL * (1.0 - iirAmountB)) + (inputSampleL * iirAmountB);
            inputSampleL -= iirSampleBL;
            if (fabs(iirSampleBR) < 1.18e-37)
                iirSampleBR = 0.0;
            iirSampleBR = (iirSampleBR * (1.0 - iirAmountB)) + (inputSampleR * iirAmountB);
            inputSampleR -= iirSampleBR;

            if (outPad != 1.0) {
                inputSampleL *= outPad;
                inputSampleR *= outPad;
            }

            //begin 64 bit stereo floating point dither
            //int expon; frexp((double)inputSampleL, &expon);
            fpdL ^= fpdL << 13;
            fpdL ^= fpdL >> 17;
            fpdL ^= fpdL << 5;
            //inputSampleL += ((double(fpdL)-uint32_t(0x7fffffff)) * 1.1e-44l * pow(2,expon+62));
            //frexp((double)inputSampleR, &expon);
            fpdR ^= fpdR << 13;
            fpdR ^= fpdR >> 17;
            fpdR ^= fpdR << 5;
            //inputSampleR += ((double(fpdR)-uint32_t(0x7fffffff)) * 1.1e-44l * pow(2,expon+62));
            //end 64 bit stereo floating point dither

            *out1 = inputSampleL;
            *out2 = inputSampleR;

            *in1++;
            *in2++;
            *out1++;
            *out2++;
        }
    }
};
class Highpass {

    uint32_t fpdL;
    uint32_t fpdR;
    //default stuff

    float A;
    float B;
    float C;
    double iirSampleAL;
    double iirSampleBL;
    double iirSampleAR;
    double iirSampleBR;
    bool fpFlip;

    double sampleRate = 48000;
    double getSampleRate() const { return sampleRate; }

public:
    Highpass() { reset(); }
    void reset() {
        A = 0.0;
        B = 0.5;
        C = 1.0;
        iirSampleAL = 0.0;
        iirSampleBL = 0.0;
        iirSampleAR = 0.0;
        iirSampleBR = 0.0;
        fpdL = 0x9e3779b9u;
        fpdR = 0x1234567u;
        fpFlip = true;
        //this is reset: values being initialized only once. Startup values, whatever they are.
    }
    void prepare(double sr) {
        sampleRate = sr;
        reset();
    }
    void set(int n, double v) {
        switch (n) {
            case 0:
                A = float(v);
                break;
            case 1:
                B = float(v);
                break;
            case 2:
                C = float(v);
                break;
        }
    }
    void process(double** inputs, double** outputs, int sampleFrames) {
        double* in1 = inputs[0];
        double* in2 = inputs[1];
        double* out1 = outputs[0];
        double* out2 = outputs[1];

        double overallscale = 1.0;
        overallscale /= 44100.0;
        overallscale *= getSampleRate();
        double iirAmount = pow(A, 3) / overallscale;
        double tight = (B * 2.0) - 1.0;
        double wet = C;
        //removed extra dry variable
        double offset;
        double inputSampleL;
        double inputSampleR;
        double outputSampleL;
        double outputSampleR;

        iirAmount += (iirAmount * tight * tight);
        if (tight > 0)
            tight /= 1.5;
        else
            tight /= 3.0;
        //we are setting it up so that to either extreme we can get an audible sound,
        //but sort of scaled so small adjustments don't shift the cutoff frequency yet.
        if (iirAmount <= 0.0)
            iirAmount = 0.0;
        if (iirAmount > 1.0)
            iirAmount = 1.0;
        //handle the change in cutoff frequency

        while (--sampleFrames >= 0) {
            inputSampleL = *in1;
            inputSampleR = *in2;
            if (fabs(inputSampleL) < 1.18e-23)
                inputSampleL = fpdL * 1.18e-17;
            if (fabs(inputSampleR) < 1.18e-23)
                inputSampleR = fpdR * 1.18e-17;
            outputSampleL = inputSampleL;
            outputSampleR = inputSampleR;

            if (tight > 0)
                offset = (1 - tight) + (fabs(inputSampleL) * tight);
            else
                offset = (1 + tight) + ((1 - fabs(inputSampleL)) * tight);
            if (offset < 0)
                offset = 0;
            if (offset > 1)
                offset = 1;
            if (fpFlip) {
                iirSampleAL =
                    (iirSampleAL * (1 - (offset * iirAmount))) + (inputSampleL * (offset * iirAmount));
                outputSampleL = outputSampleL - iirSampleAL;
            } else {
                iirSampleBL =
                    (iirSampleBL * (1 - (offset * iirAmount))) + (inputSampleL * (offset * iirAmount));
                outputSampleL = outputSampleL - iirSampleBL;
            }

            if (tight > 0)
                offset = (1 - tight) + (fabs(inputSampleR) * tight);
            else
                offset = (1 + tight) + ((1 - fabs(inputSampleR)) * tight);
            if (offset < 0)
                offset = 0;
            if (offset > 1)
                offset = 1;
            if (fpFlip) {
                iirSampleAR =
                    (iirSampleAR * (1 - (offset * iirAmount))) + (inputSampleR * (offset * iirAmount));
                outputSampleR = outputSampleR - iirSampleAR;
            } else {
                iirSampleBR =
                    (iirSampleBR * (1 - (offset * iirAmount))) + (inputSampleR * (offset * iirAmount));
                outputSampleR = outputSampleR - iirSampleBR;
            }
            fpFlip = !fpFlip;

            if (wet < 1.0)
                outputSampleL = (outputSampleL * wet) + (inputSampleL * (1.0 - wet));
            if (wet < 1.0)
                outputSampleR = (outputSampleR * wet) + (inputSampleR * (1.0 - wet));

            //begin 64 bit stereo floating point dither
            //int expon; frexp((double)inputSampleL, &expon);
            fpdL ^= fpdL << 13;
            fpdL ^= fpdL >> 17;
            fpdL ^= fpdL << 5;
            //inputSampleL += ((double(fpdL)-uint32_t(0x7fffffff)) * 1.1e-44l * pow(2,expon+62));
            //frexp((double)inputSampleR, &expon);
            fpdR ^= fpdR << 13;
            fpdR ^= fpdR >> 17;
            fpdR ^= fpdR << 5;
            //inputSampleR += ((double(fpdR)-uint32_t(0x7fffffff)) * 1.1e-44l * pow(2,expon+62));
            //end 64 bit stereo floating point dither

            *out1 = outputSampleL;
            *out2 = outputSampleR;

            *in1++;
            *in2++;
            *out1++;
            *out2++;
        }
    }
};
class Lowpass {

    uint32_t fpdL;
    uint32_t fpdR;
    //default stuff

    float A;
    float B;
    float C;
    double iirSampleAL;
    double iirSampleBL;
    double iirSampleAR;
    double iirSampleBR;
    bool fpFlip;

    double sampleRate = 48000;
    double getSampleRate() const { return sampleRate; }

public:
    Lowpass() { reset(); }
    void reset() {
        A = 1.0;
        B = 0.5;
        C = 1.0;
        iirSampleAL = 0.0;
        iirSampleBL = 0.0;
        iirSampleAR = 0.0;
        iirSampleBR = 0.0;
        fpdL = 0x9e3779b9u;
        fpdR = 0x1234567u;
        fpFlip = true;
        //this is reset: values being initialized only once. Startup values, whatever they are.
    }
    void prepare(double sr) {
        sampleRate = sr;
        reset();
    }
    void set(int n, double v) {
        switch (n) {
            case 0:
                A = float(v);
                break;
            case 1:
                B = float(v);
                break;
            case 2:
                C = float(v);
                break;
        }
    }
    void process(double** inputs, double** outputs, int sampleFrames) {
        double* in1 = inputs[0];
        double* in2 = inputs[1];
        double* out1 = outputs[0];
        double* out2 = outputs[1];

        double overallscale = 1.0;
        overallscale /= 44100.0;
        overallscale *= getSampleRate();
        double iirAmount = (pow(A, 2) + A) / 2.0;
        iirAmount /= overallscale;
        double tight = (B * 2.0) - 1.0;
        double wet = C;
        //removed extra dry variable
        double offset;
        double inputSampleL;
        double inputSampleR;
        double outputSampleL;
        double outputSampleR;

        iirAmount += (iirAmount * tight * tight);
        if (tight > 0)
            tight /= 1.5;
        else
            tight /= 3.0;
        //we are setting it up so that to either extreme we can get an audible sound,
        //but sort of scaled so small adjustments don't shift the cutoff frequency yet.
        if (iirAmount <= 0.0)
            iirAmount = 0.0;
        if (iirAmount > 1.0)
            iirAmount = 1.0;
        //handle the change in cutoff frequency

        while (--sampleFrames >= 0) {
            inputSampleL = *in1;
            inputSampleR = *in2;
            if (fabs(inputSampleL) < 1.18e-23)
                inputSampleL = fpdL * 1.18e-17;
            if (fabs(inputSampleR) < 1.18e-23)
                inputSampleR = fpdR * 1.18e-17;

            outputSampleL = inputSampleL;
            outputSampleR = inputSampleR;

            if (tight > 0)
                offset = (1 - tight) + (fabs(inputSampleL) * tight);
            else
                offset = (1 + tight) + ((1 - fabs(inputSampleL)) * tight);
            if (offset < 0)
                offset = 0;
            if (offset > 1)
                offset = 1;
            if (fpFlip) {
                iirSampleAL =
                    (iirSampleAL * (1 - (offset * iirAmount))) + (inputSampleL * (offset * iirAmount));
                outputSampleL = iirSampleAL;
            } else {
                iirSampleBL =
                    (iirSampleBL * (1 - (offset * iirAmount))) + (inputSampleL * (offset * iirAmount));
                outputSampleL = iirSampleBL;
            }

            if (tight > 0)
                offset = (1 - tight) + (fabs(inputSampleR) * tight);
            else
                offset = (1 + tight) + ((1 - fabs(inputSampleR)) * tight);
            if (offset < 0)
                offset = 0;
            if (offset > 1)
                offset = 1;
            if (fpFlip) {
                iirSampleAR =
                    (iirSampleAR * (1 - (offset * iirAmount))) + (inputSampleR * (offset * iirAmount));
                outputSampleR = iirSampleAR;
            } else {
                iirSampleBR =
                    (iirSampleBR * (1 - (offset * iirAmount))) + (inputSampleR * (offset * iirAmount));
                outputSampleR = iirSampleBR;
            }
            fpFlip = !fpFlip;

            if (wet < 1.0)
                outputSampleL = (outputSampleL * wet) + (inputSampleL * (1.0 - wet));
            if (wet < 1.0)
                outputSampleR = (outputSampleR * wet) + (inputSampleR * (1.0 - wet));

            //begin 64 bit stereo floating point dither
            //int expon; frexp((double)inputSampleL, &expon);
            fpdL ^= fpdL << 13;
            fpdL ^= fpdL >> 17;
            fpdL ^= fpdL << 5;
            //inputSampleL += ((double(fpdL)-uint32_t(0x7fffffff)) * 1.1e-44l * pow(2,expon+62));
            //frexp((double)inputSampleR, &expon);
            fpdR ^= fpdR << 13;
            fpdR ^= fpdR >> 17;
            fpdR ^= fpdR << 5;
            //inputSampleR += ((double(fpdR)-uint32_t(0x7fffffff)) * 1.1e-44l * pow(2,expon+62));
            //end 64 bit stereo floating point dither

            *out1 = outputSampleL;
            *out2 = outputSampleR;

            *in1++;
            *in2++;
            *out1++;
            *out2++;
        }
    }
};
class Chorus {

    uint32_t fpdL;
    uint32_t fpdR;
    //default stuff
    const static int totalsamples = 16386;
    Ring<float, 16386> dL;
    Ring<float, 16386> dR;
    double sweep;
    int gcount;
    double airPrevL;
    double airEvenL;
    double airOddL;
    double airFactorL;
    double airPrevR;
    double airEvenR;
    double airOddR;
    double airFactorR;
    bool fpFlip;

    float A;
    float B;
    float C;

    double sampleRate = 48000;
    double getSampleRate() const { return sampleRate; }

public:
    Chorus() { reset(); }
    void reset() {
        dL.clear();
        dR.clear();
        A = 0.5;
        B = 0.5;
        C = 0.5;

        sweep = 3.141592653589793238 / 2.0;
        gcount = 0;
        airPrevL = 0.0;
        airEvenL = 0.0;
        airOddL = 0.0;
        airFactorL = 0.0;
        airPrevR = 0.0;
        airEvenR = 0.0;
        airOddR = 0.0;
        airFactorR = 0.0;
        fpFlip = true;
        fpdL = 0x9e3779b9u;
        fpdR = 0x1234567u;
        //this is reset: values being initialized only once. Startup values, whatever they are.
    }
    void prepare(double sr) {
        sampleRate = sr;
        reset();
    }
    void set(int n, double v) {
        switch (n) {
            case 0:
                A = float(v);
                break;
            case 1:
                B = float(v);
                break;
            case 2:
                C = float(v);
                break;
        }
    }
    void process(double** inputs, double** outputs, int sampleFrames) {
        double* in1 = inputs[0];
        double* in2 = inputs[1];
        double* out1 = outputs[0];
        double* out2 = outputs[1];

        double overallscale = 1.0;
        overallscale /= 44100.0;
        overallscale *= getSampleRate();

        double speed = pow(A, 4) * 0.001;
        speed *= overallscale;
        int loopLimit = (int)(totalsamples * 0.499);
        int count;
        double range = pow(B, 4) * loopLimit * 0.499;
        double wet = C;
        double modulation = range * wet;
        //removed extra dry variable
        double tupi = 3.141592653589793238 * 2.0;
        double offset;
        //this is a double buffer so we will be splitting it in two

        double inputSampleL;
        double inputSampleR;
        double drySampleL;
        double drySampleR;

        while (--sampleFrames >= 0) {
            inputSampleL = *in1;
            inputSampleR = *in2;
            if (fabs(inputSampleL) < 1.18e-23)
                inputSampleL = fpdL * 1.18e-17;
            if (fabs(inputSampleR) < 1.18e-23)
                inputSampleR = fpdR * 1.18e-17;
            drySampleL = inputSampleL;
            drySampleR = inputSampleR;

            airFactorL = airPrevL - inputSampleL;
            if (fpFlip) {
                airEvenL += airFactorL;
                airOddL -= airFactorL;
                airFactorL = airEvenL;
            } else {
                airOddL += airFactorL;
                airEvenL -= airFactorL;
                airFactorL = airOddL;
            }
            airOddL = (airOddL - ((airOddL - airEvenL) / 256.0)) / 1.0001;
            airEvenL = (airEvenL - ((airEvenL - airOddL) / 256.0)) / 1.0001;
            airPrevL = inputSampleL;
            inputSampleL += (airFactorL * wet);
            //air, compensates for loss of highs in flanger's interpolation

            airFactorR = airPrevR - inputSampleR;
            if (fpFlip) {
                airEvenR += airFactorR;
                airOddR -= airFactorR;
                airFactorR = airEvenR;
            } else {
                airOddR += airFactorR;
                airEvenR -= airFactorR;
                airFactorR = airOddR;
            }
            airOddR = (airOddR - ((airOddR - airEvenR) / 256.0)) / 1.0001;
            airEvenR = (airEvenR - ((airEvenR - airOddR) / 256.0)) / 1.0001;
            airPrevR = inputSampleR;
            inputSampleR += (airFactorR * wet);
            //air, compensates for loss of highs in flanger's interpolation

            if (gcount < 1 || gcount > loopLimit) {
                gcount = loopLimit;
            }
            count = gcount;
            dL[count + loopLimit] = dL[count] = inputSampleL;
            dR[count + loopLimit] = dR[count] = inputSampleR;
            gcount--;
            //double buffer

            offset = range + (modulation * sin(sweep));
            count += (int)floor(offset);

            inputSampleL = dL[count] * (1 - (offset - floor(offset))); //less as value moves away from .0
            inputSampleL += dL[count + 1]; //we can assume always using this in one way or another?
            inputSampleL += (dL[count + 2] * (offset - floor(offset))); //greater as value moves away from .0
            inputSampleL -= (((dL[count] - dL[count + 1]) - (dL[count + 1] - dL[count + 2])) /
                             50); //interpolation hacks 'r us

            inputSampleR = dR[count] * (1 - (offset - floor(offset))); //less as value moves away from .0
            inputSampleR += dR[count + 1]; //we can assume always using this in one way or another?
            inputSampleR += (dR[count + 2] * (offset - floor(offset))); //greater as value moves away from .0
            inputSampleR -= (((dR[count] - dR[count + 1]) - (dR[count + 1] - dR[count + 2])) /
                             50); //interpolation hacks 'r us

            inputSampleL *= 0.5; //to get a comparable level
            inputSampleR *= 0.5; //to get a comparable level
            //sliding

            sweep += speed;
            if (sweep > tupi) {
                sweep -= tupi;
            }
            //still scrolling through the samples, remember

            if (wet != 1.0) {
                inputSampleL = (inputSampleL * wet) + (drySampleL * (1.0 - wet));
                inputSampleR = (inputSampleR * wet) + (drySampleR * (1.0 - wet));
            }

            //begin 64 bit stereo floating point dither
            //int expon; frexp((double)inputSampleL, &expon);
            fpdL ^= fpdL << 13;
            fpdL ^= fpdL >> 17;
            fpdL ^= fpdL << 5;
            //inputSampleL += ((double(fpdL)-uint32_t(0x7fffffff)) * 1.1e-44l * pow(2,expon+62));
            //frexp((double)inputSampleR, &expon);
            fpdR ^= fpdR << 13;
            fpdR ^= fpdR >> 17;
            fpdR ^= fpdR << 5;
            //inputSampleR += ((double(fpdR)-uint32_t(0x7fffffff)) * 1.1e-44l * pow(2,expon+62));
            //end 64 bit stereo floating point dither
            fpFlip = !fpFlip;

            *out1 = inputSampleL;
            *out2 = inputSampleR;

            *in1++;
            *in2++;
            *out1++;
            *out2++;
        }
    }
};
class PurestEcho {

    const static int totalsamples = 65535;
    Ring<double, 65535> dL;
    Ring<double, 65535> dR;
    int gcount;

    uint32_t fpdL;
    uint32_t fpdR;
    //default stuff

    float A;
    float B;
    float C;
    float D;
    float E; //parameters. Always 0-1, and we scale/alter them elsewhere.

    double sampleRate = 48000;
    double getSampleRate() const { return sampleRate; }

public:
    PurestEcho() { reset(); }
    void reset() {
        dL.clear();
        dR.clear();
        A = 1.0;
        B = 1.0;
        C = 0.0;
        D = 0.0;
        E = 0.0;

        gcount = 0;
        fpdL = 0x9e3779b9u;
        fpdR = 0x1234567u;
        //this is reset: values being initialized only once. Startup values, whatever they are.
    }
    void prepare(double sr) {
        sampleRate = sr;
        reset();
    }
    void set(int n, double v) {
        switch (n) {
            case 0:
                A = float(v);
                break;
            case 1:
                B = float(v);
                break;
            case 2:
                C = float(v);
                break;
            case 3:
                D = float(v);
                break;
            case 4:
                E = float(v);
                break;
        }
    }
    void process(double** inputs, double** outputs, int sampleFrames) {
        double* in1 = inputs[0];
        double* in2 = inputs[1];
        double* out1 = outputs[0];
        double* out2 = outputs[1];

        int loopLimit = (int)(totalsamples * 0.499);
        //this is a double buffer so we will be splitting it in two

        double time = pow(A, 2) * 0.999;
        double tap1 = B;
        double tap2 = C;
        double tap3 = D;
        double tap4 = E;

        double gainTrim = 1.0 / (1.0 + tap1 + tap2 + tap3 + tap4);
        //this becomes our equal-loudness mechanic. 0.2 to 1.0 gain on all things.
        double tapsTrim = gainTrim * 0.5;
        //the taps interpolate and require half that gain: 0.1 to 0.5 on all taps.

        int position1 = (int)(loopLimit * time * 0.25);
        int position2 = (int)(loopLimit * time * 0.5);
        int position3 = (int)(loopLimit * time * 0.75);
        int position4 = (int)(loopLimit * time);
        //basic echo information: we're taking four equally spaced echoes and setting their levels as desired.
        //position4 is what you'd have for 'just set a delay time'

        double volAfter1 = (loopLimit * time * 0.25) - position1;
        double volAfter2 = (loopLimit * time * 0.5) - position2;
        double volAfter3 = (loopLimit * time * 0.75) - position3;
        double volAfter4 = (loopLimit * time) - position4;
        //these are 0-1: casting to an (int) truncates fractional numbers towards zero (and is faster than floor() )
        //so, when we take the integer number (all above zero) and subtract it from the real value, we get 0-1
        double volBefore1 = (1.0 - volAfter1) * tap1;
        double volBefore2 = (1.0 - volAfter2) * tap2;
        double volBefore3 = (1.0 - volAfter3) * tap3;
        double volBefore4 = (1.0 - volAfter4) * tap4;
        //and if we are including a bit of the previous/next sample to interpolate, then if the sample position is 1.0001
        //we'll be leaning most heavily on the 'before' sample which is nearer to us, and the 'after' sample is almost not used.
        //if the sample position is 1.9999, the 'after' sample is strong and 'before' is almost not used.

        volAfter1 *= tap1;
        volAfter2 *= tap2;
        volAfter3 *= tap3;
        volAfter4 *= tap4;
        //and like with volBefore, we also want to scale this 'interpolate' to the loudness of this tap.
        //We do it here because we can do it only once per audio buffer, not on every sample. This assumes we're
        //not moving the tap every sample: if so we'd have to do this every sample as well.

        int oneBefore1 = position1 - 1;
        int oneBefore2 = position2 - 1;
        int oneBefore3 = position3 - 1;
        int oneBefore4 = position4 - 1;
        if (oneBefore1 < 0)
            oneBefore1 = 0;
        if (oneBefore2 < 0)
            oneBefore2 = 0;
        if (oneBefore3 < 0)
            oneBefore3 = 0;
        if (oneBefore4 < 0)
            oneBefore4 = 0;
        int oneAfter1 = position1 + 1;
        int oneAfter2 = position2 + 1;
        int oneAfter3 = position3 + 1;
        int oneAfter4 = position4 + 1;
        //this is setting up the way we interpolate samples: we're doing an echo-darkening thing
        //to make it sound better. Pretty much no acoustic delay in human-breathable air will give
        //you zero attenuation at 22 kilohertz: forget this at your peril ;)

        double delaysBufferL;
        double delaysBufferR;

        double inputSampleL;
        double inputSampleR;

        while (--sampleFrames >= 0) {
            inputSampleL = *in1;
            inputSampleR = *in2;
            if (fabs(inputSampleL) < 1.18e-23)
                inputSampleL = fpdL * 1.18e-17;
            if (fabs(inputSampleR) < 1.18e-23)
                inputSampleR = fpdR * 1.18e-17;

            if (gcount < 0 || gcount > loopLimit)
                gcount = loopLimit;
            dL[gcount + loopLimit] = dL[gcount] = inputSampleL * tapsTrim;
            dR[gcount + loopLimit] = dR[gcount] =
                inputSampleR * tapsTrim; //this is how the double buffer works:
            //we can look for delay taps without ever having to 'wrap around' within our calculation.
            //As long as the delay tap is less than our loop limit we can always just add it to where we're
            //at, and get a valid sample back right away, no matter where we are in the buffer.
            //The 0.5 is taking into account the interpolation, by padding down the whole buffer.

            delaysBufferL = (dL[gcount + oneBefore4] * volBefore4);
            delaysBufferL += (dL[gcount + oneAfter4] * volAfter4);
            delaysBufferL += (dL[gcount + oneBefore3] * volBefore3);
            delaysBufferL += (dL[gcount + oneAfter3] * volAfter3);
            delaysBufferL += (dL[gcount + oneBefore2] * volBefore2);
            delaysBufferL += (dL[gcount + oneAfter2] * volAfter2);
            delaysBufferL += (dL[gcount + oneBefore1] * volBefore1);
            delaysBufferL += (dL[gcount + oneAfter1] * volAfter1);

            delaysBufferR = (dR[gcount + oneBefore4] * volBefore4);
            delaysBufferR += (dR[gcount + oneAfter4] * volAfter4);
            delaysBufferR += (dR[gcount + oneBefore3] * volBefore3);
            delaysBufferR += (dR[gcount + oneAfter3] * volAfter3);
            delaysBufferR += (dR[gcount + oneBefore2] * volBefore2);
            delaysBufferR += (dR[gcount + oneAfter2] * volAfter2);
            delaysBufferR += (dR[gcount + oneBefore1] * volBefore1);
            delaysBufferR += (dR[gcount + oneAfter1] * volAfter1);
            //These are the interpolated samples. We're adding them first, because we know they're smaller
            //and while the value of delaysBuffer is small we'll add similarly small values to it. Note the order.

            delaysBufferL += (dL[gcount + position4] * tap4);
            delaysBufferL += (dL[gcount + position3] * tap3);
            delaysBufferL += (dL[gcount + position2] * tap2);
            delaysBufferL += (dL[gcount + position1] * tap1);

            delaysBufferR += (dR[gcount + position4] * tap4);
            delaysBufferR += (dR[gcount + position3] * tap3);
            delaysBufferR += (dR[gcount + position2] * tap2);
            delaysBufferR += (dR[gcount + position1] * tap1);
            //These are the primary samples for the echo, and we're adding them last. As before we're starting with the
            //most delayed echoes, and ending with what we think might be the loudest echo. We're building this delaybuffer
            //from the faintest noises to the loudest, to avoid adding a bunch of teeny values at the end.
            //You can of course put the last echo as loudest, but with diminishing echo volumes this is optimal.
            //This technique is also present in other plugins such as Iron Oxide.

            inputSampleL = (inputSampleL * gainTrim) + delaysBufferL;
            inputSampleR = (inputSampleR * gainTrim) + delaysBufferR;
            //this could be just inputSample += d[gcount+position1];
            //for literally a single, full volume echo combined with dry.
            //What I'm doing is making the echoes more interesting.

            gcount--;

            //begin 64 bit stereo floating point dither
            //int expon; frexp((double)inputSampleL, &expon);
            fpdL ^= fpdL << 13;
            fpdL ^= fpdL >> 17;
            fpdL ^= fpdL << 5;
            //inputSampleL += ((double(fpdL)-uint32_t(0x7fffffff)) * 1.1e-44l * pow(2,expon+62));
            //frexp((double)inputSampleR, &expon);
            fpdR ^= fpdR << 13;
            fpdR ^= fpdR >> 17;
            fpdR ^= fpdR << 5;
            //inputSampleR += ((double(fpdR)-uint32_t(0x7fffffff)) * 1.1e-44l * pow(2,expon+62));
            //end 64 bit stereo floating point dither

            *out1 = inputSampleL;
            *out2 = inputSampleR;

            *in1++;
            *in2++;
            *out1++;
            *out2++;
        }
    }
};
class Reverb {

    double biquadA[11];
    double biquadB[11];
    double biquadC[11];

    Ring<double, 8111> aAL;
    Ring<double, 7511> aBL;
    Ring<double, 7311> aCL;
    Ring<double, 6911> aDL;
    Ring<double, 6311> aEL;
    Ring<double, 6111> aFL;
    Ring<double, 5511> aGL;
    Ring<double, 4911> aHL;
    Ring<double, 4511> aIL;
    Ring<double, 4311> aJL;
    Ring<double, 3911> aKL;
    Ring<double, 3311> aLL;
    Ring<double, 3111> aML;

    Ring<double, 8111> aAR;
    Ring<double, 7511> aBR;
    Ring<double, 7311> aCR;
    Ring<double, 6911> aDR;
    Ring<double, 6311> aER;
    Ring<double, 6111> aFR;
    Ring<double, 5511> aGR;
    Ring<double, 4911> aHR;
    Ring<double, 4511> aIR;
    Ring<double, 4311> aJR;
    Ring<double, 3911> aKR;
    Ring<double, 3311> aLR;
    Ring<double, 3111> aMR;

    int countA, delayA;
    int countB, delayB;
    int countC, delayC;
    int countD, delayD;
    int countE, delayE;
    int countF, delayF;
    int countG, delayG;
    int countH, delayH;
    int countI, delayI;
    int countJ, delayJ;
    int countK, delayK;
    int countL, delayL;
    int countM, delayM;

    double feedbackAL, vibAL, depthA;
    double feedbackBL, vibBL, depthB;
    double feedbackCL, vibCL, depthC;
    double feedbackDL, vibDL, depthD;
    double feedbackEL, vibEL, depthE;
    double feedbackFL, vibFL, depthF;
    double feedbackGL, vibGL, depthG;
    double feedbackHL, vibHL, depthH;

    double feedbackAR, vibAR;
    double feedbackBR, vibBR;
    double feedbackCR, vibCR;
    double feedbackDR, vibDR;
    double feedbackER, vibER;
    double feedbackFR, vibFR;
    double feedbackGR, vibGR;
    double feedbackHR, vibHR;

    uint32_t fpdL;
    uint32_t fpdR;
    //default stuff

    float A;
    float B;

    double sampleRate = 48000;
    double getSampleRate() const { return sampleRate; }

public:
    Reverb() { reset(); }
    void reset() {
        aAL.clear();
        aBL.clear();
        aCL.clear();
        aDL.clear();
        aEL.clear();
        aFL.clear();
        aGL.clear();
        aHL.clear();
        aIL.clear();
        aJL.clear();
        aKL.clear();
        aLL.clear();
        aML.clear();
        aAR.clear();
        aBR.clear();
        aCR.clear();
        aDR.clear();
        aER.clear();
        aFR.clear();
        aGR.clear();
        aHR.clear();
        aIR.clear();
        aJR.clear();
        aKR.clear();
        aLR.clear();
        aMR.clear();
        for (int x = 0; x < 11; x++) {
            biquadA[x] = 0.0;
            biquadB[x] = 0.0;
            biquadC[x] = 0.0;
        }

        feedbackAL = feedbackAR = 0.0;
        feedbackBL = feedbackBR = 0.0;
        feedbackCL = feedbackCR = 0.0;
        feedbackDL = feedbackDR = 0.0;
        feedbackEL = feedbackER = 0.0;
        feedbackFL = feedbackFR = 0.0;
        feedbackGL = feedbackGR = 0.0;
        feedbackHL = feedbackHR = 0.0;

        int count;

        //maximum value needed will be delay * 100, plus 206 (absolute max vibrato depth)

        //maximum value will be delay * 100

        //maximum value will be delay * 100
        countA = 1;
        delayA = 79;
        countB = 1;
        delayB = 73;
        countC = 1;
        delayC = 71;
        countD = 1;
        delayD = 67;
        countE = 1;
        delayE = 61;
        countF = 1;
        delayF = 59;
        countG = 1;
        delayG = 53;
        countH = 1;
        delayH = 47;
        //the householder matrices
        countI = 1;
        delayI = 43;
        countJ = 1;
        delayJ = 41;
        countK = 1;
        delayK = 37;
        countL = 1;
        delayL = 31;
        //the allpasses
        countM = 1;
        delayM = 29;
        //the predelay
        depthA = 0.003251;
        depthB = 0.002999;
        depthC = 0.002917;
        depthD = 0.002749;
        depthE = 0.002503;
        depthF = 0.002423;
        depthG = 0.002146;
        depthH = 0.002088;
        //the individual vibrato rates for the delays
        vibAL = 0.37;
        vibBL = 0.37;
        vibCL = 0.37;
        vibDL = 0.37;
        vibEL = 0.37;
        vibFL = 0.37;
        vibGL = 0.37;
        vibHL = 0.37;

        vibAR = 0.37;
        vibBR = 0.37;
        vibCR = 0.37;
        vibDR = 0.37;
        vibER = 0.37;
        vibFR = 0.37;
        vibGR = 0.37;
        vibHR = 0.37;

        A = 0.5;
        B = 0.5;

        fpdL = 0x9e3779b9u;
        fpdR = 0x1234567u;
        //this is reset: values being initialized only once. Startup values, whatever they are.
    }
    void prepare(double sr) {
        sampleRate = sr;
        reset();
    }
    void set(int n, double v) {
        switch (n) {
            case 0:
                A = float(v);
                break;
            case 1:
                B = float(v);
                break;
        }
    }
    void process(double** inputs, double** outputs, int sampleFrames) {
        double* in1 = inputs[0];
        double* in2 = inputs[1];
        double* out1 = outputs[0];
        double* out2 = outputs[1];

        double big = A;
        double wet = B;
        double vibSpeed = 0.1;
        double vibDepth = 7.0;
        double size = (pow(big, 2) * 75.0) + 25.0;
        double depthFactor = 1.0 - pow((1.0 - (0.82 - (((1.0 - big) * 0.7) + (size * 0.002)))), 4);
        double blend = 0.955 - (size * 0.007);
        double regen = depthFactor * 0.5;

        delayA = 79 * size;
        delayB = 73 * size;
        delayC = 71 * size;
        delayD = 67 * size;
        delayE = 61 * size;
        delayF = 59 * size;
        delayG = 53 * size;
        delayH = 47 * size;
        delayI = 43 * size;
        delayJ = 41 * size;
        delayK = 37 * size;
        delayL = 31 * size;
        delayM = 29 * size;

        biquadC[0] = biquadB[0] = biquadA[0] = (10000.0 - (big * wet * 3000.0)) / getSampleRate();
        biquadA[1] = 1.618033988749894848204586;
        biquadB[1] = 0.618033988749894848204586;
        biquadC[1] = 0.5;

        double K = tan(M_PI * biquadA[0]); //lowpass
        double norm = 1.0 / (1.0 + K / biquadA[1] + K * K);
        biquadA[2] = K * K * norm;
        biquadA[3] = 2.0 * biquadA[2];
        biquadA[4] = biquadA[2];
        biquadA[5] = 2.0 * (K * K - 1.0) * norm;
        biquadA[6] = (1.0 - K / biquadA[1] + K * K) * norm;

        K = tan(M_PI * biquadA[0]);
        norm = 1.0 / (1.0 + K / biquadB[1] + K * K);
        biquadB[2] = K * K * norm;
        biquadB[3] = 2.0 * biquadB[2];
        biquadB[4] = biquadB[2];
        biquadB[5] = 2.0 * (K * K - 1.0) * norm;
        biquadB[6] = (1.0 - K / biquadB[1] + K * K) * norm;

        K = tan(M_PI * biquadC[0]);
        norm = 1.0 / (1.0 + K / biquadC[1] + K * K);
        biquadC[2] = K * K * norm;
        biquadC[3] = 2.0 * biquadC[2];
        biquadC[4] = biquadC[2];
        biquadC[5] = 2.0 * (K * K - 1.0) * norm;
        biquadC[6] = (1.0 - K / biquadC[1] + K * K) * norm;

        while (--sampleFrames >= 0) {
            double inputSampleL = *in1;
            double inputSampleR = *in2;
            if (fabs(inputSampleL) < 1.18e-23)
                inputSampleL = fpdL * 1.18e-17;
            if (fabs(inputSampleR) < 1.18e-23)
                inputSampleR = fpdR * 1.18e-17;
            double drySampleL = inputSampleL;
            double drySampleR = inputSampleR;

            aML[countM] = inputSampleL;
            aMR[countM] = inputSampleR;
            countM++;
            if (countM < 0 || countM > delayM) {
                countM = 0;
            }
            inputSampleL = aML[countM];
            inputSampleR = aMR[countM];
            //predelay

            double tempSampleL = (inputSampleL * biquadA[2]) + biquadA[7];
            biquadA[7] = (inputSampleL * biquadA[3]) - (tempSampleL * biquadA[5]) + biquadA[8];
            biquadA[8] = (inputSampleL * biquadA[4]) - (tempSampleL * biquadA[6]);
            inputSampleL = tempSampleL; //like mono AU, 7 and 8 store L channel

            double tempSampleR = (inputSampleR * biquadA[2]) + biquadA[9];
            biquadA[9] = (inputSampleR * biquadA[3]) - (tempSampleR * biquadA[5]) + biquadA[10];
            biquadA[10] = (inputSampleR * biquadA[4]) - (tempSampleR * biquadA[6]);
            inputSampleR = tempSampleR; //note: 9 and 10 store the R channel

            inputSampleL *= wet;
            inputSampleR *= wet;
            //we're going to use this as a kind of balance since the reverb buildup can be so large

            inputSampleL = sin(inputSampleL);
            inputSampleR = sin(inputSampleR);

            double allpassIL = inputSampleL;
            double allpassJL = inputSampleL;
            double allpassKL = inputSampleL;
            double allpassLL = inputSampleL;

            double allpassIR = inputSampleR;
            double allpassJR = inputSampleR;
            double allpassKR = inputSampleR;
            double allpassLR = inputSampleR;

            int allpasstemp = countI + 1;
            if (allpasstemp < 0 || allpasstemp > delayI) {
                allpasstemp = 0;
            }
            allpassIL -= aIL[allpasstemp] * 0.5;
            aIL[countI] = allpassIL;
            allpassIL *= 0.5;
            allpassIR -= aIR[allpasstemp] * 0.5;
            aIR[countI] = allpassIR;
            allpassIR *= 0.5;
            countI++;
            if (countI < 0 || countI > delayI) {
                countI = 0;
            }
            allpassIL += (aIL[countI]);
            allpassIR += (aIR[countI]);

            allpasstemp = countJ + 1;
            if (allpasstemp < 0 || allpasstemp > delayJ) {
                allpasstemp = 0;
            }
            allpassJL -= aJL[allpasstemp] * 0.5;
            aJL[countJ] = allpassJL;
            allpassJL *= 0.5;
            allpassJR -= aJR[allpasstemp] * 0.5;
            aJR[countJ] = allpassJR;
            allpassJR *= 0.5;
            countJ++;
            if (countJ < 0 || countJ > delayJ) {
                countJ = 0;
            }
            allpassJL += (aJL[countJ]);
            allpassJR += (aJR[countJ]);

            allpasstemp = countK + 1;
            if (allpasstemp < 0 || allpasstemp > delayK) {
                allpasstemp = 0;
            }
            allpassKL -= aKL[allpasstemp] * 0.5;
            aKL[countK] = allpassKL;
            allpassKL *= 0.5;
            allpassKR -= aKR[allpasstemp] * 0.5;
            aKR[countK] = allpassKR;
            allpassKR *= 0.5;
            countK++;
            if (countK < 0 || countK > delayK) {
                countK = 0;
            }
            allpassKL += (aKL[countK]);
            allpassKR += (aKR[countK]);

            allpasstemp = countL + 1;
            if (allpasstemp < 0 || allpasstemp > delayL) {
                allpasstemp = 0;
            }
            allpassLL -= aLL[allpasstemp] * 0.5;
            aLL[countL] = allpassLL;
            allpassLL *= 0.5;
            allpassLR -= aLR[allpasstemp] * 0.5;
            aLR[countL] = allpassLR;
            allpassLR *= 0.5;
            countL++;
            if (countL < 0 || countL > delayL) {
                countL = 0;
            }
            allpassLL += (aLL[countL]);
            allpassLR += (aLR[countL]);
            //the big allpass in front of everything

            aAL[countA] = allpassLL + feedbackAL;
            aBL[countB] = allpassKL + feedbackBL;
            aCL[countC] = allpassJL + feedbackCL;
            aDL[countD] = allpassIL + feedbackDL;
            aEL[countE] = allpassIL + feedbackEL;
            aFL[countF] = allpassJL + feedbackFL;
            aGL[countG] = allpassKL + feedbackGL;
            aHL[countH] = allpassLL + feedbackHL; //L

            aAR[countA] = allpassLR + feedbackAR;
            aBR[countB] = allpassKR + feedbackBR;
            aCR[countC] = allpassJR + feedbackCR;
            aDR[countD] = allpassIR + feedbackDR;
            aER[countE] = allpassIR + feedbackER;
            aFR[countF] = allpassJR + feedbackFR;
            aGR[countG] = allpassKR + feedbackGR;
            aHR[countH] = allpassLR + feedbackHR; //R

            countA++;
            if (countA < 0 || countA > delayA) {
                countA = 0;
            }
            countB++;
            if (countB < 0 || countB > delayB) {
                countB = 0;
            }
            countC++;
            if (countC < 0 || countC > delayC) {
                countC = 0;
            }
            countD++;
            if (countD < 0 || countD > delayD) {
                countD = 0;
            }
            countE++;
            if (countE < 0 || countE > delayE) {
                countE = 0;
            }
            countF++;
            if (countF < 0 || countF > delayF) {
                countF = 0;
            }
            countG++;
            if (countG < 0 || countG > delayG) {
                countG = 0;
            }
            countH++;
            if (countH < 0 || countH > delayH) {
                countH = 0;
            }
            //the Householder matrices (shared between channels, offset is stereo)

            vibAL += (depthA * vibSpeed);
            vibBL += (depthB * vibSpeed);
            vibCL += (depthC * vibSpeed);
            vibDL += (depthD * vibSpeed);
            vibEL += (depthE * vibSpeed);
            vibFL += (depthF * vibSpeed);
            vibGL += (depthG * vibSpeed);
            vibHL += (depthH * vibSpeed); //L

            vibAR += (depthA * vibSpeed);
            vibBR += (depthB * vibSpeed);
            vibCR += (depthC * vibSpeed);
            vibDR += (depthD * vibSpeed);
            vibER += (depthE * vibSpeed);
            vibFR += (depthF * vibSpeed);
            vibGR += (depthG * vibSpeed);
            vibHR += (depthH * vibSpeed); //R
            //Depth is shared, but each started at a random position

            double offsetAL = (sin(vibAL) + 1.0) * vibDepth;
            double offsetBL = (sin(vibBL) + 1.0) * vibDepth;
            double offsetCL = (sin(vibCL) + 1.0) * vibDepth;
            double offsetDL = (sin(vibDL) + 1.0) * vibDepth;
            double offsetEL = (sin(vibEL) + 1.0) * vibDepth;
            double offsetFL = (sin(vibFL) + 1.0) * vibDepth;
            double offsetGL = (sin(vibGL) + 1.0) * vibDepth;
            double offsetHL = (sin(vibHL) + 1.0) * vibDepth; //L

            double offsetAR = (sin(vibAR) + 1.0) * vibDepth;
            double offsetBR = (sin(vibBR) + 1.0) * vibDepth;
            double offsetCR = (sin(vibCR) + 1.0) * vibDepth;
            double offsetDR = (sin(vibDR) + 1.0) * vibDepth;
            double offsetER = (sin(vibER) + 1.0) * vibDepth;
            double offsetFR = (sin(vibFR) + 1.0) * vibDepth;
            double offsetGR = (sin(vibGR) + 1.0) * vibDepth;
            double offsetHR = (sin(vibHR) + 1.0) * vibDepth; //R

            int workingAL = countA + offsetAL;
            int workingBL = countB + offsetBL;
            int workingCL = countC + offsetCL;
            int workingDL = countD + offsetDL;
            int workingEL = countE + offsetEL;
            int workingFL = countF + offsetFL;
            int workingGL = countG + offsetGL;
            int workingHL = countH + offsetHL; //L

            int workingAR = countA + offsetAR;
            int workingBR = countB + offsetBR;
            int workingCR = countC + offsetCR;
            int workingDR = countD + offsetDR;
            int workingER = countE + offsetER;
            int workingFR = countF + offsetFR;
            int workingGR = countG + offsetGR;
            int workingHR = countH + offsetHR; //R

            double interpolAL = (aAL[workingAL - ((workingAL > delayA) ? delayA + 1 : 0)] *
                                 (1 - (offsetAL - floor(offsetAL))));
            interpolAL += (aAL[workingAL + 1 - ((workingAL + 1 > delayA) ? delayA + 1 : 0)] *
                           ((offsetAL - floor(offsetAL))));

            double interpolBL = (aBL[workingBL - ((workingBL > delayB) ? delayB + 1 : 0)] *
                                 (1 - (offsetBL - floor(offsetBL))));
            interpolBL += (aBL[workingBL + 1 - ((workingBL + 1 > delayB) ? delayB + 1 : 0)] *
                           ((offsetBL - floor(offsetBL))));

            double interpolCL = (aCL[workingCL - ((workingCL > delayC) ? delayC + 1 : 0)] *
                                 (1 - (offsetCL - floor(offsetCL))));
            interpolCL += (aCL[workingCL + 1 - ((workingCL + 1 > delayC) ? delayC + 1 : 0)] *
                           ((offsetCL - floor(offsetCL))));

            double interpolDL = (aDL[workingDL - ((workingDL > delayD) ? delayD + 1 : 0)] *
                                 (1 - (offsetDL - floor(offsetDL))));
            interpolDL += (aDL[workingDL + 1 - ((workingDL + 1 > delayD) ? delayD + 1 : 0)] *
                           ((offsetDL - floor(offsetDL))));

            double interpolEL = (aEL[workingEL - ((workingEL > delayE) ? delayE + 1 : 0)] *
                                 (1 - (offsetEL - floor(offsetEL))));
            interpolEL += (aEL[workingEL + 1 - ((workingEL + 1 > delayE) ? delayE + 1 : 0)] *
                           ((offsetEL - floor(offsetEL))));

            double interpolFL = (aFL[workingFL - ((workingFL > delayF) ? delayF + 1 : 0)] *
                                 (1 - (offsetFL - floor(offsetFL))));
            interpolFL += (aFL[workingFL + 1 - ((workingFL + 1 > delayF) ? delayF + 1 : 0)] *
                           ((offsetFL - floor(offsetFL))));

            double interpolGL = (aGL[workingGL - ((workingGL > delayG) ? delayG + 1 : 0)] *
                                 (1 - (offsetGL - floor(offsetGL))));
            interpolGL += (aGL[workingGL + 1 - ((workingGL + 1 > delayG) ? delayG + 1 : 0)] *
                           ((offsetGL - floor(offsetGL))));

            double interpolHL = (aHL[workingHL - ((workingHL > delayH) ? delayH + 1 : 0)] *
                                 (1 - (offsetHL - floor(offsetHL))));
            interpolHL += (aHL[workingHL + 1 - ((workingHL + 1 > delayH) ? delayH + 1 : 0)] *
                           ((offsetHL - floor(offsetHL))));
            //L

            double interpolAR = (aAR[workingAR - ((workingAR > delayA) ? delayA + 1 : 0)] *
                                 (1 - (offsetAR - floor(offsetAR))));
            interpolAR += (aAR[workingAR + 1 - ((workingAR + 1 > delayA) ? delayA + 1 : 0)] *
                           ((offsetAR - floor(offsetAR))));

            double interpolBR = (aBR[workingBR - ((workingBR > delayB) ? delayB + 1 : 0)] *
                                 (1 - (offsetBR - floor(offsetBR))));
            interpolBR += (aBR[workingBR + 1 - ((workingBR + 1 > delayB) ? delayB + 1 : 0)] *
                           ((offsetBR - floor(offsetBR))));

            double interpolCR = (aCR[workingCR - ((workingCR > delayC) ? delayC + 1 : 0)] *
                                 (1 - (offsetCR - floor(offsetCR))));
            interpolCR += (aCR[workingCR + 1 - ((workingCR + 1 > delayC) ? delayC + 1 : 0)] *
                           ((offsetCR - floor(offsetCR))));

            double interpolDR = (aDR[workingDR - ((workingDR > delayD) ? delayD + 1 : 0)] *
                                 (1 - (offsetDR - floor(offsetDR))));
            interpolDR += (aDR[workingDR + 1 - ((workingDR + 1 > delayD) ? delayD + 1 : 0)] *
                           ((offsetDR - floor(offsetDR))));

            double interpolER = (aER[workingER - ((workingER > delayE) ? delayE + 1 : 0)] *
                                 (1 - (offsetER - floor(offsetER))));
            interpolER += (aER[workingER + 1 - ((workingER + 1 > delayE) ? delayE + 1 : 0)] *
                           ((offsetER - floor(offsetER))));

            double interpolFR = (aFR[workingFR - ((workingFR > delayF) ? delayF + 1 : 0)] *
                                 (1 - (offsetFR - floor(offsetFR))));
            interpolFR += (aFR[workingFR + 1 - ((workingFR + 1 > delayF) ? delayF + 1 : 0)] *
                           ((offsetFR - floor(offsetFR))));

            double interpolGR = (aGR[workingGR - ((workingGR > delayG) ? delayG + 1 : 0)] *
                                 (1 - (offsetGR - floor(offsetGR))));
            interpolGR += (aGR[workingGR + 1 - ((workingGR + 1 > delayG) ? delayG + 1 : 0)] *
                           ((offsetGR - floor(offsetGR))));

            double interpolHR = (aHR[workingHR - ((workingHR > delayH) ? delayH + 1 : 0)] *
                                 (1 - (offsetHR - floor(offsetHR))));
            interpolHR += (aHR[workingHR + 1 - ((workingHR + 1 > delayH) ? delayH + 1 : 0)] *
                           ((offsetHR - floor(offsetHR))));
            //R

            interpolAL = ((1.0 - blend) * interpolAL) +
                         (aAL[workingAL - ((workingAL > delayA) ? delayA + 1 : 0)] * blend);
            interpolBL = ((1.0 - blend) * interpolBL) +
                         (aBL[workingBL - ((workingBL > delayB) ? delayB + 1 : 0)] * blend);
            interpolCL = ((1.0 - blend) * interpolCL) +
                         (aCL[workingCL - ((workingCL > delayC) ? delayC + 1 : 0)] * blend);
            interpolDL = ((1.0 - blend) * interpolDL) +
                         (aDL[workingDL - ((workingDL > delayD) ? delayD + 1 : 0)] * blend);
            interpolEL = ((1.0 - blend) * interpolEL) +
                         (aEL[workingEL - ((workingEL > delayE) ? delayE + 1 : 0)] * blend);
            interpolFL = ((1.0 - blend) * interpolFL) +
                         (aFL[workingFL - ((workingFL > delayF) ? delayF + 1 : 0)] * blend);
            interpolGL = ((1.0 - blend) * interpolGL) +
                         (aGL[workingGL - ((workingGL > delayG) ? delayG + 1 : 0)] * blend);
            interpolHL = ((1.0 - blend) * interpolHL) +
                         (aHL[workingHL - ((workingHL > delayH) ? delayH + 1 : 0)] * blend); //L

            interpolAR = ((1.0 - blend) * interpolAR) +
                         (aAR[workingAR - ((workingAR > delayA) ? delayA + 1 : 0)] * blend);
            interpolBR = ((1.0 - blend) * interpolBR) +
                         (aBR[workingBR - ((workingBR > delayB) ? delayB + 1 : 0)] * blend);
            interpolCR = ((1.0 - blend) * interpolCR) +
                         (aCR[workingCR - ((workingCR > delayC) ? delayC + 1 : 0)] * blend);
            interpolDR = ((1.0 - blend) * interpolDR) +
                         (aDR[workingDR - ((workingDR > delayD) ? delayD + 1 : 0)] * blend);
            interpolER = ((1.0 - blend) * interpolER) +
                         (aER[workingER - ((workingER > delayE) ? delayE + 1 : 0)] * blend);
            interpolFR = ((1.0 - blend) * interpolFR) +
                         (aFR[workingFR - ((workingFR > delayF) ? delayF + 1 : 0)] * blend);
            interpolGR = ((1.0 - blend) * interpolGR) +
                         (aGR[workingGR - ((workingGR > delayG) ? delayG + 1 : 0)] * blend);
            interpolHR = ((1.0 - blend) * interpolHR) +
                         (aHR[workingHR - ((workingHR > delayH) ? delayH + 1 : 0)] * blend); //R

            feedbackAL = (interpolAL - (interpolBL + interpolCL + interpolDL)) * regen;
            feedbackBL = (interpolBL - (interpolAL + interpolCL + interpolDL)) * regen;
            feedbackCL = (interpolCL - (interpolAL + interpolBL + interpolDL)) * regen;
            feedbackDL = (interpolDL - (interpolAL + interpolBL + interpolCL)) *
                         regen; //Householder feedback matrix, L

            feedbackEL = (interpolEL - (interpolFL + interpolGL + interpolHL)) * regen;
            feedbackFL = (interpolFL - (interpolEL + interpolGL + interpolHL)) * regen;
            feedbackGL = (interpolGL - (interpolEL + interpolFL + interpolHL)) * regen;
            feedbackHL = (interpolHL - (interpolEL + interpolFL + interpolGL)) *
                         regen; //Householder feedback matrix, L

            feedbackAR = (interpolAR - (interpolBR + interpolCR + interpolDR)) * regen;
            feedbackBR = (interpolBR - (interpolAR + interpolCR + interpolDR)) * regen;
            feedbackCR = (interpolCR - (interpolAR + interpolBR + interpolDR)) * regen;
            feedbackDR = (interpolDR - (interpolAR + interpolBR + interpolCR)) *
                         regen; //Householder feedback matrix, R

            feedbackER = (interpolER - (interpolFR + interpolGR + interpolHR)) * regen;
            feedbackFR = (interpolFR - (interpolER + interpolGR + interpolHR)) * regen;
            feedbackGR = (interpolGR - (interpolER + interpolFR + interpolHR)) * regen;
            feedbackHR = (interpolHR - (interpolER + interpolFR + interpolGR)) *
                         regen; //Householder feedback matrix, R

            inputSampleL = (interpolAL + interpolBL + interpolCL + interpolDL + interpolEL + interpolFL +
                            interpolGL + interpolHL) /
                           8.0;
            inputSampleR = (interpolAR + interpolBR + interpolCR + interpolDR + interpolER + interpolFR +
                            interpolGR + interpolHR) /
                           8.0;

            tempSampleL = (inputSampleL * biquadB[2]) + biquadB[7];
            biquadB[7] = (inputSampleL * biquadB[3]) - (tempSampleL * biquadB[5]) + biquadB[8];
            biquadB[8] = (inputSampleL * biquadB[4]) - (tempSampleL * biquadB[6]);
            inputSampleL = tempSampleL; //like mono AU, 7 and 8 store L channel

            tempSampleR = (inputSampleR * biquadB[2]) + biquadB[9];
            biquadB[9] = (inputSampleR * biquadB[3]) - (tempSampleR * biquadB[5]) + biquadB[10];
            biquadB[10] = (inputSampleR * biquadB[4]) - (tempSampleR * biquadB[6]);
            inputSampleR = tempSampleR; //note: 9 and 10 store the R channel

            if (inputSampleL > 1.0)
                inputSampleL = 1.0;
            if (inputSampleL < -1.0)
                inputSampleL = -1.0;
            if (inputSampleR > 1.0)
                inputSampleR = 1.0;
            if (inputSampleR < -1.0)
                inputSampleR = -1.0;
            //without this, you can get a NaN condition where it spits out DC offset at full blast!

            inputSampleL = asin(inputSampleL);
            inputSampleR = asin(inputSampleR);

            tempSampleL = (inputSampleL * biquadC[2]) + biquadC[7];
            biquadC[7] = (inputSampleL * biquadC[3]) - (tempSampleL * biquadC[5]) + biquadC[8];
            biquadC[8] = (inputSampleL * biquadC[4]) - (tempSampleL * biquadC[6]);
            inputSampleL = tempSampleL; //like mono AU, 7 and 8 store L channel

            tempSampleR = (inputSampleR * biquadC[2]) + biquadC[9];
            biquadC[9] = (inputSampleR * biquadC[3]) - (tempSampleR * biquadC[5]) + biquadC[10];
            biquadC[10] = (inputSampleR * biquadC[4]) - (tempSampleR * biquadC[6]);
            inputSampleR = tempSampleR; //note: 9 and 10 store the R channel

            if (wet != 1.0) {
                inputSampleL += (drySampleL * (1.0 - wet));
                inputSampleR += (drySampleR * (1.0 - wet));
            }

            //begin 64 bit stereo floating point dither
            //int expon; frexp((double)inputSampleL, &expon);
            fpdL ^= fpdL << 13;
            fpdL ^= fpdL >> 17;
            fpdL ^= fpdL << 5;
            //inputSampleL += ((double(fpdL)-uint32_t(0x7fffffff)) * 1.1e-44l * pow(2,expon+62));
            //frexp((double)inputSampleR, &expon);
            fpdR ^= fpdR << 13;
            fpdR ^= fpdR >> 17;
            fpdR ^= fpdR << 5;
            //inputSampleR += ((double(fpdR)-uint32_t(0x7fffffff)) * 1.1e-44l * pow(2,expon+62));
            //end 64 bit stereo floating point dither

            *out1 = inputSampleL;
            *out2 = inputSampleR;

            *in1++;
            *in2++;
            *out1++;
            *out2++;
        }
    }
};
class Mojo {

    uint32_t fpdL;
    uint32_t fpdR;
    //default stuff

    float A;

    double sampleRate = 48000;
    double getSampleRate() const { return sampleRate; }

public:
    Mojo() { reset(); }
    void reset() {
        A = 0.5;
        fpdL = 0x9e3779b9u;
        fpdR = 0x1234567u;
        //this is reset: values being initialized only once. Startup values, whatever they are.
    }
    void prepare(double sr) {
        sampleRate = sr;
        reset();
    }
    void set(int n, double v) {
        switch (n) {
            case 0:
                A = float(v);
                break;
        }
    }
    void process(double** inputs, double** outputs, int sampleFrames) {
        double* in1 = inputs[0];
        double* in2 = inputs[1];
        double* out1 = outputs[0];
        double* out2 = outputs[1];

        double gain = pow(10.0, ((A * 24.0) - 12.0) / 20.0);

        while (--sampleFrames >= 0) {
            double inputSampleL = *in1;
            double inputSampleR = *in2;
            if (fabs(inputSampleL) < 1.18e-23)
                inputSampleL = fpdL * 1.18e-17;
            if (fabs(inputSampleR) < 1.18e-23)
                inputSampleR = fpdR * 1.18e-17;

            if (gain != 1.0) {
                inputSampleL *= gain;
                inputSampleR *= gain;
            }

            double mojo = pow(fabs(inputSampleL), 0.25);
            if (mojo > 0.0)
                inputSampleL = (sin(inputSampleL * mojo * M_PI * 0.5) / mojo) * 0.987654321;
            //mojo is the one that flattens WAAAAY out very softly before wavefolding
            mojo = pow(fabs(inputSampleR), 0.25);
            if (mojo > 0.0)
                inputSampleR = (sin(inputSampleR * mojo * M_PI * 0.5) / mojo) * 0.987654321;
            //mojo is the one that flattens WAAAAY out very softly before wavefolding

            //begin 64 bit stereo floating point dither
            //int expon; frexp((double)inputSampleL, &expon);
            fpdL ^= fpdL << 13;
            fpdL ^= fpdL >> 17;
            fpdL ^= fpdL << 5;
            //inputSampleL += ((double(fpdL)-uint32_t(0x7fffffff)) * 1.1e-44l * pow(2,expon+62));
            //frexp((double)inputSampleR, &expon);
            fpdR ^= fpdR << 13;
            fpdR ^= fpdR >> 17;
            fpdR ^= fpdR << 5;
            //inputSampleR += ((double(fpdR)-uint32_t(0x7fffffff)) * 1.1e-44l * pow(2,expon+62));
            //end 64 bit stereo floating point dither

            *out1 = inputSampleL;
            *out2 = inputSampleR;

            *in1++;
            *in2++;
            *out1++;
            *out2++;
        }
    }
};
} // namespace anks::air
