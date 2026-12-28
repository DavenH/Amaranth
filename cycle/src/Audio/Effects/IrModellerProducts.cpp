#include "IrModellerProducts.h"

IrModellerGraphicProduct::IrModellerGraphicProduct(Buffer<float> impulse, Buffer<float> magnitudes) :
        impulseSamples   (impulse.size())
    ,   magnitudeSamples (magnitudes.size()) {
    impulse.copyTo(impulseSamples);
    magnitudes.copyTo(magnitudeSamples);
}

IrModellerWaveProduct::IrModellerWaveProduct(Buffer<float> samples) :
        waveSamples(samples.size()) {
    samples.copyTo(waveSamples);
}
