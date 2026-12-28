function(validate_native_runtime_symbols symbols result)
    if(NOT symbols MATCHES "SingletonRepo::SingletonRepo\\("
            OR NOT symbols MATCHES "SynthAudioSource::processBlock\\(")
        set(${result} "Missing runtime/repository witness symbols; an absent or stripped symbol table is not proof" PARENT_SCOPE)
        return()
    endif()

    set(forbidden "Panel|MorphPanel|MorphSlider|HSlider|CubeDisplay|MainPanel|PlaybackPanel|OscControlPanel|ZoomPanel|Interactor|Interactor2D|Interactor3D|ParameterGroup|Initializer|(CycleTestSupport::)?CycleTestHarness|Waveform3D|Spectrum3D|Envelope2D|EffectGuiRegistry|GuilessEffect|DirectEffectUI|DelayUI|ReverbUI|EqualizerUI|UnisonUI|WaveshaperUI|IrModellerUI")

    string(REPLACE "\n" ";" lines "${symbols}")
    foreach(line IN LISTS lines)
        if(line MATCHES "(^|[^A-Za-z0-9_:])(${forbidden})(::|-in-|$)")
            set(${result} "Legacy presentation implementation dependency: ${line}" PARENT_SCOPE)
            return()
        endif()
    endforeach()
    set(${result} "" PARENT_SCOPE)
endfunction()
