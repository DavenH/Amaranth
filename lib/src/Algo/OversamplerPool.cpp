#include "Oversampler.h"
#include "../App/SingletonRepo.h"
#include "../App/MemoryPool.h"
#include "../Definitions.h"

Oversampler::Oversampler(SingletonRepo* repo, int kernelSize) :
        Oversampler(kernelSize) {
    memoryBuf = getObj(MemoryPool).getAudioPool();
}
