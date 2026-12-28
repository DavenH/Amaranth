#include "Oversampler.h"
#include "FirDecimator.h"
#include "../App/SingletonRepo.h"
#include "../App/MemoryPool.h"
#include "../Definitions.h"

Oversampler::Oversampler(SingletonRepo* repo) :
        Oversampler() {
    memoryBuf = getObj(MemoryPool).getAudioPool();
}

FirDecimator::FirDecimator(SingletonRepo* repo, int kernelSize) :
        FirDecimator(kernelSize) {
    memoryBuf = getObj(MemoryPool).getAudioPool();
}
