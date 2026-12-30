#include "ConvReverb.h"
#include "FFT.h"
#include "../Array/VecOps.h"
#include "../Util/Arithmetic.h"
#include "../Definitions.h"

ConvReverb::ConvReverb() :
        outBuffer(2)
    ,   wetLevel(0.5f)
    ,   dryLevel(1.f) {
}

void ConvReverb::reset() {
    headBlockSize   = 0;
    tailBlockSize   = 0;
    tailInputPos    = 0;

    headConvolver.reset();
    tailConvolver.reset();
    neckConvolver.reset();

    memory.clear();
    neckInput.nullify();
}

void ConvReverb::clearHistory() {
    tailInputPos = 0;
    headConvolver.clearHistory();
    if (!neckInput.empty()) {
        memory.zero();
        neckConvolver.clearHistory();
        if (tailConvolver.active) {
            tailConvolver.clearHistory();
        }
    }
}

void ConvReverb::init(int headSize, int tailSize, const Buffer<float>& kernel) {
    reset();

    if(headSize == 0 || tailSize == 0) {
        return;
    }

    headSize = jmax(1, headSize);

    if(headSize > tailSize) {
        std::swap(headSize, tailSize);
    }

    headBlockSize = NumberUtils::nextPower2(headSize);
    tailBlockSize = NumberUtils::nextPower2(tailSize);

    // test after setting vars
    if(kernel.empty()) {
        return;
    }

    while (tailBlockSize > kernel.size() / 2) {
        tailBlockSize /= 2;
    }

    if (tailBlockSize <= headBlockSize) {
        headConvolver.init(headBlockSize, kernel);
        return;
    }

    headConvolver.init(headBlockSize, kernel.withSize(tailBlockSize));
    neckConvolver.init(tailBlockSize / 2, kernel.section(tailBlockSize, tailBlockSize));
    tailConvolver.active = kernel.size() > 2 * tailBlockSize;
    memory.ensureSize((tailConvolver.active ? 5 : 3) * tailBlockSize);
    neckInput = memory.place(tailBlockSize);
    neckOutput = memory.place(tailBlockSize);
    neckPrecalc = memory.place(tailBlockSize);
    if (tailConvolver.active) {
        tailConvolver.init(tailBlockSize, kernel.offset(2 * tailBlockSize));
        tailOutput = memory.place(tailBlockSize);
        tailPrecalc = memory.place(tailBlockSize);
    }
    memory.zero();
}

void ConvReverb::process(
        const Buffer<float>& input,
        Buffer<float> output) {

    headConvolver.process(input, output);

    if (neckInput.empty()) {
        return;
    }
    int samplesDone = 0;

    while (samplesDone < input.size()) {
        int remaining = input.size() - samplesDone;
        int samplesToDo = jmin(remaining, headBlockSize - (tailInputPos % headBlockSize));

        jassert(tailInputPos + samplesToDo <= tailBlockSize);

        auto destination = output.section(samplesDone, samplesToDo);
        destination.add(neckPrecalc.section(tailInputPos, samplesToDo));
        if (tailConvolver.active) {
            destination.add(tailPrecalc.section(tailInputPos, samplesToDo));
        }

        // fill input buffer for tail convolution
        input.section(samplesDone, samplesToDo).copyTo(neckInput + tailInputPos);
        tailInputPos += samplesToDo;

        jassert(tailInputPos <= tailBlockSize);

        // Prior spectra are already available. Spread their products across
        // the incoming block, leaving only the newest spectrum for its end.
        if (tailConvolver.active) {
            tailConvolver.accumulateHistory(tailInputPos);
        }

        // convolution: first tail block
        if (tailInputPos % neckConvolver.getBlockSize() == 0) {
            jassert(tailInputPos >= headBlockSize);

            int blockOffset = tailInputPos - neckConvolver.getBlockSize();
            neckConvolver.process(neckInput.section(blockOffset, neckConvolver.getBlockSize()),
                                  neckOutput.section(blockOffset, neckConvolver.getBlockSize()));

            if (tailInputPos == tailBlockSize) {
                std::swap(neckPrecalc, neckOutput);
            }
        }

        // convolution: 2nd - nth tail block
        if (tailConvolver.active && tailInputPos == tailBlockSize) {
            std::swap(tailPrecalc, tailOutput);

            tailConvolver.process(neckInput, tailOutput);
        }

        if (tailInputPos == tailBlockSize) {
            tailInputPos = 0;
        }

        samplesDone += samplesToDo;
    }
}

#ifdef USE_ACCELERATE
// Retain vDSP's split layout across all products. Interleaved complex
// multiply-adds would stride through both spectra twice per partition.
DSPSplitComplex BlockConvolver::Partition::split() const {
    auto* real = reinterpret_cast<float*>(data.get());
    return { real, real + size };
}
#endif

void BlockConvolver::Partition::transform(Transform& fft, Buffer<float> samples) {
  #ifdef USE_ACCELERATE
    fft.forward(samples);
    FloatVectorOperations::copy(split().realp, fft.getSplitSpectrum().realp, 2 * size);
  #else
    fft.forwardReal(samples).getStorage().copyTo(data);
  #endif
}

void BlockConvolver::Partition::inverse(Transform& fft, Buffer<float> samples) const {
  #ifdef USE_ACCELERATE
    FloatVectorOperations::copy(fft.getSplitSpectrum().realp, split().realp, 2 * size);
    fft.inverse(samples);
  #else
    fft.inverse(data, samples);
  #endif
}

void BlockConvolver::Partition::addProduct(const Partition& a, const Partition& b) {
  #ifdef USE_ACCELERATE
    auto x = a.split();
    auto y = b.split();
    auto z = split();
    // DC and Nyquist share bin zero but are independent real products.
    const float dc = z.realp[0] + x.realp[0] * y.realp[0];
    const float nyquist = z.imagp[0] + x.imagp[0] * y.imagp[0];
    vDSP_zvma(&x, 1, &y, 1, &z, 1, &z, 1, size);
    z.realp[0] = dc;
    z.imagp[0] = nyquist;
  #else
    // IPP's CCS format holds DC and Nyquist in separate complex bins.
    data.addProduct(a.data, b.data);
  #endif
}

void BlockConvolver::reset() {
    blockSize       = 0;
    numBlocks       = 0;
    accumulated     = 0;
    historySize     = 0;
    currSegment     = 0;
    active          = true;
    useNoise        = false;

    memory.clear();
    cplxMemory.clear();

    inputBlocks.clear();
    kernelBlocks.clear();
}

void BlockConvolver::init(int sizeOfBlock, const Buffer<float>& kernel) {
    init(sizeOfBlock, kernel, false);
}

void BlockConvolver::init(int sizeOfBlock, int kernelSize, float decay) {
    init(sizeOfBlock, Buffer<float>(nullptr, kernelSize), true);
    baseNoiseLevel = {0.f, 1.f};
    noiseDecay = decay;
}

BlockConvolver::BlockConvolver() :
        useNoise(false)
    ,   active(true)
    ,   numBlocks(0)
    ,   currSegment(0)
    ,   inputBufferPos(0)
    ,   seed(0)
    ,   blockSize(0)
    ,   baseNoiseLevel{}
    ,   noiseDecay(0) {
    // The FFT and its buffers belong exclusively to this stateful convolver.
    fft.setExclusiveRealtimeAccess(true);
}

void BlockConvolver::init(int sizeOfBlock, const Buffer<float>& kernel, bool usesNoise) {
    reset();
    jassert(sizeOfBlock > 0);

    sizeOfBlock     = NumberUtils::nextPower2(sizeOfBlock);
    useNoise        = usesNoise;
    blockSize       = sizeOfBlock;
    numBlocks       = static_cast<int>(::ceilf(kernel.size() / float(blockSize)));
    inputBufferPos  = 0;
    currSegment     = 0;

    int segmentSize = 2 * blockSize;
    int complexSize = blockSize + 1; // in Complex32 units (8 bytes)

    fft.allocate(segmentSize, Transform::ScaleType::DivInvByN);

    int complexReserve = complexSize * (numBlocks * 2 + 3);

    cplxMemory  .resize(complexReserve);
    memory      .resize(blockSize * 2 + segmentSize + (useNoise ? numBlocks : 0));
    cplxMemory  .zero();
    memory      .zero();

    sumBuffer     = { cplxMemory.place(complexSize), blockSize };
    convBuffer    = { cplxMemory.place(complexSize), blockSize };

    overlapBuffer = memory.place(blockSize);
    inputBuffer   = memory.place(blockSize);
    fftBuffer     = memory.place(segmentSize);

    kernelBlocks.clear();
    inputBlocks.clear();

    for (int i = 0; i < numBlocks; ++i) {
        Partition segment { cplxMemory.place(complexSize), blockSize };

        int remaining = kernel.size() - (i * blockSize);
        int fftLen = (remaining >= blockSize) ? blockSize : remaining;

        Partition irSegment { cplxMemory.place(complexSize), blockSize };

        kernel.section(i * blockSize, fftLen).copyTo(fftBuffer);

        fftBuffer.offset(fftLen).zero();
        irSegment.transform(fft, fftBuffer);

        kernelBlocks.push_back(irSegment);
        inputBlocks.push_back(segment);
    }
}

void BlockConvolver::clearHistory() {
    memory.zero();
    currSegment = 0;
    inputBufferPos = 0;
    historySize = 0;
    accumulated = 0;
}

void BlockConvolver::accumulateHistory(int samples) {
    const int end = (int) ((int64_t) historySize * samples / blockSize);
    if (accumulated == 0) {
        sumBuffer.data.zero();
    }
    while (accumulated < end) {
        ++accumulated;
        const int index = (currSegment + accumulated) % numBlocks;
        sumBuffer.addProduct(kernelBlocks[accumulated], inputBlocks[index]);
    }
}

void BlockConvolver::process(const Buffer<float>& input, Buffer<float> output) {
    if (numBlocks == 0) {
        output.zero();
        return;
    }

    int samplesProcessed = 0;

    while (samplesProcessed < input.size()) {
        bool inputWasEmpty   = inputBufferPos == 0;
        int samplesToProcess = jmin(input.size() - samplesProcessed, blockSize - inputBufferPos);

        input.section(samplesProcessed, samplesToProcess).copyTo(inputBuffer + inputBufferPos);
        
        inputBuffer.copyTo(fftBuffer);
        fftBuffer.offset(blockSize).zero();
        inputBlocks[currSegment].transform(fft, fftBuffer);

        if (inputWasEmpty) {
            accumulateHistory(blockSize);
        }

        sumBuffer.data.copyTo(convBuffer.data);
        convBuffer.addProduct(kernelBlocks[0], inputBlocks[currSegment]);
        
        convBuffer.inverse(fft, fftBuffer);
        VecOps::add(
            fftBuffer + inputBufferPos,
            overlapBuffer + inputBufferPos,
            output.section(samplesProcessed, samplesToProcess)
        );

        inputBufferPos += samplesToProcess;

        if (inputBufferPos == blockSize) {
            inputBuffer.zero();
            inputBufferPos = 0;

            fftBuffer.offset(blockSize).copyTo(overlapBuffer);
            accumulated = 0;
            historySize = jmin(historySize + 1, numBlocks - 1);
            currSegment = (currSegment > 0) ? currSegment - 1 : numBlocks - 1;
        }

        samplesProcessed += samplesToProcess;
    }
}

void ConvReverb::basicConvolve(
        Buffer<float> input,
        Buffer<float> response,
        Buffer<float> output) {
    jassert(output.size() >= input.size() + response.size() - 1);

    if(response.size() > input.size())
        std::swap(input, response);

    output.zero();
    for(int i = 0; i < response.size(); ++i) {
        for(int j = 0; j <= i; ++j) {
            output[i] += response[j] * input[i - j];
        }
    }

    for(int i = response.size(); i < input.size(); ++i) {
        for(int j = 0; j < response.size(); ++j) {
            output[i] += response[j] * input[i - j];
        }
    }

    for(int i = input.size(); i < input.size() + response.size() - 1; ++i){
        for(int j = i - input.size() + 1; j < response.size(); ++j) {
            output[i] += response[j] * input[i - j];
        }
    }
}

void ConvReverb::test() {
    test(44100, 131072, 512,    8192,   512,    false,  false);
    test(44100, 131072, 512,    8192,   512,    false,  true);
}

void ConvReverb::test(int inputSize, int irSize,
                      int headSize, int tailSize,
                      int bufferSize,
                      bool refCheck, bool useTwoStage) {
    int seed = (bufferSize ^ irSize ^ inputSize) % bufferSize;

    ScopedAlloc<float> memory(inputSize + irSize + bufferSize + (inputSize + irSize - 1) * 2);
    Buffer<float> in    = memory.place(inputSize);
    Buffer<float> ir    = memory.place(irSize);
    Buffer<float> buffer= memory.place(bufferSize);
    Buffer<float> out   = memory.place(inputSize + irSize - 1);
    Buffer<float> outCtrl = memory.place(inputSize + irSize - 1);

    memory.zero();

    Random random;

    in.zero();
    in.section(inputSize / 10, inputSize / 5).set(1.f); // .ramp(0.1f, 0.1f);
    in.section(inputSize / 4, inputSize / 2).set(-1.f); //ramp(-0.1f, -0.1f);
    in.front() = 1;
    ir.ramp(0.01f, 0.1f).inv().sin();

    if(refCheck) {
        basicConvolve(in, ir, outCtrl);
    }

    BlockConvolver simpleConvolver;

    useTwoStage ?
            init(headSize, tailSize, ir) :
            simpleConvolver.init(bufferSize, ir);

    int processedIn = 0, processedOut = 0;

    timer.start();

    while(processedOut < out.size()) {
        int maxToProcess    = jmax(1, seed % bufferSize); //jmax(1, random.nextInt(bufferSize - 1));
        int remainingOut    = out.size() - processedOut;
        int remainingIn     = in.size() - processedIn;
        int toProcessOut    = jmin(remainingOut, maxToProcess);
        int toProcessIn     = jmin(remainingIn, maxToProcess);

        seed = seed * 37 + 331;

        Buffer<float> subBuffer = buffer.withSize(toProcessIn);

        if(toProcessIn > 0)
            in.section(processedIn, toProcessIn).copyTo(subBuffer);

        useTwoStage ?
                process(subBuffer, out.section(processedOut, toProcessOut)) :
                simpleConvolver.process(subBuffer, out.section(processedOut, toProcessOut));

        processedOut += toProcessOut;
        processedIn += toProcessIn;
    }

    timer.stop();

    if (refCheck) {
        int     diffSamples     = 0;
        float   absTolerance    = 0.001f * float(ir.size());
        float   relTolerance    = 0.0001f * logf(float(ir.size()));

        for (int i = 0; i < outCtrl.size(); ++i) {
            float a = out[i];
            float b = outCtrl[i];

            if (fabsf(a) > 1 && fabsf(b) > 1) {
                float absError = fabsf(a - b);
                float relError = absError / b;

                if(relError > relTolerance && absError > absTolerance)
                    ++diffSamples;
            }
        }
    } else {
//      sout << "Performance Test:\t" << (useTwoStage ? "2-stage" : "1-stage") << " input " << inputSize << ", IR " << irSize << ", blocksize 1-"
//           << bufferSize << " => Clocks: " << (int) timer.getClocks() << ", clk/input: " << int(timer.getClocks() / inputSize)
//           << "\n";
    }
}
