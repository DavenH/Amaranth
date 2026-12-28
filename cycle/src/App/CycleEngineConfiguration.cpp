#include <mutex>

#include <Algo/Resampling.h>
#include <App/AppConstants.h>
#include <App/Settings.h>
#include <Curve/GuideCurveMesh.h>
#include <UI/Presentation/TimeSurfaceStylePresentation.h>
#include <Util/StatusChecker.h>

#include "CycleEngineConfiguration.h"
#include "../Util/CycleEnums.h"
#include "../../CycleDefs.h"

void CycleEngineConfiguration::prepareDspEnvironment(SingletonRepo* repo) {
  #ifdef USE_IPP
    static std::once_flag initialized;
    std::call_once(initialized, [] { ippInit(); });
    checkIppStatus(ippSetNumThreads(1));
    checkIppStatus(ippSetDenormAreZeros(1));
  #else
    juce::ignoreUnused(repo);
  #endif
}

void CycleEngineConfiguration::setConstants(AppConstants& constants) {
    using namespace Constants;
    const String fontFace = platformSplit("Verdana", "Helvetica", "Ubuntu");

    constants.setConstant(WaveshaperPadding, 0.125);
    constants.setConstant(IrModellerPadding, 0.0625);
    constants.setConstant(FreqMargin, 0.5);
    constants.setConstant(SpectralMargin, 0.05);
    constants.setConstant(GuideCurvePadding, GuideCurveMesh::padding);
    constants.setConstant(MinLineLength, 0.001);
    constants.setConstant(DocMagicCode, static_cast<int>(0xc0dedbad));
    constants.setConstant(BuildNumber, 0);
    constants.setConstant(BetaExpiry, 0);
    constants.setConstant(ProductCode, String(ProjectInfo::versionNumber));
    constants.setConstant(ProductName, String(ProjectInfo::projectName));
    constants.setConstant(DocumentExt, "cyc");
    constants.setConstant(MaxNumVoices, 12);
    constants.setConstant(MaxUnisonOrder, 10);
    constants.setConstant(MaxDetune, 70);
    constants.setConstant(MaxCyclePeriod, 4096);
    constants.setConstant(MaxBufferSize, 8192);
    constants.setConstant(AmpTensionScale, 500);
    constants.setConstant(EnvResolution, 128);
    constants.setConstant(ResamplerLatency, 32);
    constants.setConstant(FreqTensionScale, 50);
    constants.setConstant(LogFreqTensionScale, 0.5);
    constants.setConstant(ControllerValueSaturation, 127);
    constants.setConstant(FontFace, fontFace);
}

void CycleEngineConfiguration::setDefaultSettings(Settings& settings) {
    const String companyName(ProjectInfo::companyName);
    const String projectName(ProjectInfo::projectName);
    const String path = platformSplit(
            "/" + companyName + "/" + projectName,
            "/Application Support/" + companyName + "/" + projectName,
            "/" + companyName + "/" + projectName);
    settings.setPropertiesPath(path);

    settings.addDocumentSetting(DocSettings::Declick, "Declick", true);
    settings.addDocumentSetting(DocSettings::ControlFreq, "ControlFreq", 8);
    settings.addDocumentSetting(DocSettings::SubsampleRend, "SubsampleRend", true);
    settings.addDocumentSetting(DocSettings::SubsampleRltm, "SubsampleRltm", false);
    settings.addDocumentSetting(DocSettings::PitchBendRange, "PitchBendRange", 2);
    settings.addDocumentSetting(DocSettings::DynamicEnvelopes, "DynamicEnvelopes", false);
    settings.addDocumentSetting(DocSettings::ParameterSmoothing, "ParameterSmoothing", true);
    settings.addDocumentSetting(DocSettings::ResamplingAlgoRltm, "ResamplingAlgoRltm", Resampling::Hermite);
    settings.addDocumentSetting(DocSettings::ResamplingAlgoRend, "ResamplingAlgoRend", Resampling::Sinc);
    settings.addDocumentSetting(DocSettings::OversampleFactorRltm, "OversampleFactorRltm", 1);
    settings.addDocumentSetting(DocSettings::OversampleFactorRend, "OversampleFactorRend", 2);
    settings.addDocumentSetting(DocSettings::TimeSurfaceStyle, "TimeSurfaceStyle",
            static_cast<int>(TimeSurfaceStyles::defaultStyle), true);

    using namespace AppSettings;
    settings.getGlobalSetting(IgnoringMessages) = true;
    settings.getGlobalSetting(MagnitudeDrawMode) = true;
    settings.getGlobalSetting(InterpWaveCycles) = true;
    settings.getGlobalSetting(WrapWaveCycles) = true;
    settings.getGlobalSetting(ViewVertsOnlyOnHover) = false;
    settings.getGlobalSetting(DrawWave) = false;
    settings.getGlobalSetting(Waterfall) = false;
    settings.getGlobalSetting(WaveLoaded) = false;
    settings.getGlobalSetting(DebugLogging) = false;
    settings.getGlobalSetting(NativeDialogs) = false;
    settings.getGlobalSetting(UseYellowDepth) = false;
    settings.getGlobalSetting(UseRedDepth) = false;
    settings.getGlobalSetting(UseBlueDepth) = false;
    settings.getGlobalSetting(UseLargerPoints) = false;
    settings.getGlobalSetting(TimeEnabled) = true;
    settings.getGlobalSetting(FilterEnabled) = true;
    settings.getGlobalSetting(PhaseEnabled) = true;
    settings.getGlobalSetting(ReductionFactor) = 5;
    settings.getGlobalSetting(ViewStage) = ViewStages::PostFX;
    settings.getGlobalSetting(WindowSize) = WindowSizes::FullSize;
    settings.getGlobalSetting(PitchAlgo) = PitchAlgos::AlgoAuto;
    settings.getGlobalSetting(CurrentEnvGroup) = LayerGroups::GroupVolume;
}
