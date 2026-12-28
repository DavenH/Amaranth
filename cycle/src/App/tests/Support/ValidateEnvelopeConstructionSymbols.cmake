function(validate_envelope_construction_symbols symbols result)
    set(missing
        "MeshCubeConstruction::initialisePoint(VertCube&, MorphPosition const&, float, float)"
        "MeshCubeConstruction::constrainInsertionBox(MorphPosition, float)"
        "EnvelopeMesh::spanFullTime(VertCube&)"
        "CycleEnvelopeDefaults::initialiseIfNeeded(EnvelopeMesh*, CycleEnvelopeDefaults::Kind, MorphPositioner&, float)"
        "EnvRasterizer::updateWaveform()"
    )
    set(forbidden "Panel|ZoomPanel|Interactor|Interactor2D|Interactor3D|EnvelopeInter2D|ParameterGroup|Initializer|CycleTestSupport::CycleTestHarness|Envelope2D|Waveform3D|Spectrum3D|MorphPanel|OscControlPanel")

    string(REPLACE "\r\n" "\n" symbols "${symbols}")
    string(REPLACE ";" "\\;" symbols "${symbols}")
    string(REPLACE "\n" ";" lines "${symbols}")
    foreach(line IN LISTS lines)
        string(STRIP "${line}" line)
        if(line STREQUAL "")
            continue()
        endif()
        if(line MATCHES "^[0-9A-Fa-f]+[ \t]+([A-Za-z?])[ \t]+(.+)$")
            set(type "${CMAKE_MATCH_1}")
            set(symbol "${CMAKE_MATCH_2}")
            if(type MATCHES "^[TtWw]$")
                list(REMOVE_ITEM missing "${symbol}")
            endif()
        elseif(line MATCHES "^[Uwv][ \t]+(.+)$")
            set(symbol "${CMAKE_MATCH_1}")
        else()
            set(${result} "Malformed nm symbol record: ${line}" PARENT_SCOPE)
            return()
        endif()

        # Match global implementation owners, not opaque arguments or unrelated
        # qualified types such as juce::ConcertinaPanel::PanelSizes::Panel.
        if(symbol MATCHES "(^|[^A-Za-z0-9_:])(${forbidden})(::|-in-|$)")
            set(${result} "Legacy presentation implementation in headless construction: ${line}" PARENT_SCOPE)
            return()
        endif()
    endforeach()

    if(missing)
        set(${result} "Missing positive construction/render witness definitions: ${missing}; an absent or stripped symbol table is not proof" PARENT_SCOPE)
        return()
    endif()
    set(${result} "" PARENT_SCOPE)
endfunction()
