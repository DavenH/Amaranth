include("${CMAKE_CURRENT_LIST_DIR}/ValidateEnvelopeConstructionSymbols.cmake")

set(witness_lines
    "000001 T MeshCubeConstruction::initialisePoint(VertCube&, MorphPosition const&, float, float)"
    "000002 T MeshCubeConstruction::constrainInsertionBox(MorphPosition, float)"
    "000003 T EnvelopeMesh::spanFullTime(VertCube&)"
    "000004 T CycleEnvelopeDefaults::initialiseIfNeeded(EnvelopeMesh*, CycleEnvelopeDefaults::Kind, MorphPositioner&, float)"
    "000005 T EnvRasterizer::updateWaveform()"
)
list(JOIN witness_lines "\n" witnesses)
string(APPEND witnesses "\n")
set(accepted 0)
set(rejected 0)

function(expect_boundary name symbols expected)
    set(diagnostic "Previous result must not leak into this validation")
    validate_envelope_construction_symbols("${symbols}" diagnostic)
    if(expected STREQUAL "allow")
        if(diagnostic)
            message(FATAL_ERROR "Rejected permitted fixture '${name}': ${diagnostic}")
        endif()
        math(EXPR accepted "${accepted} + 1")
        set(accepted "${accepted}" PARENT_SCOPE)
    else()
        if(NOT diagnostic MATCHES "^${expected}")
            message(FATAL_ERROR "Expected ${expected} for fixture '${name}', got '${diagnostic}'")
        endif()
        math(EXPR rejected "${rejected} + 1")
        set(rejected "${rejected}" PARENT_SCOPE)
    endif()
endfunction()

expect_boundary("defined construction witnesses" "${witnesses}" allow)
foreach(type IN ITEMS t W w)
    string(REPLACE " T " " ${type} " alternative "${witnesses}")
    expect_boundary("defined code type ${type}" "${alternative}" allow)
endforeach()
string(REPLACE " T " "\tT\t" alternative "${witnesses}")
string(REPLACE "\n" "\r\n" alternative "${alternative}")
expect_boundary("tabs and CRLF" "${alternative}" allow)
expect_boundary("unrelated JUCE nested Panel constructor"
    "${witnesses}000006 W juce::ConcertinaPanel::PanelSizes::Panel::Panel(int, int, int)" allow)
expect_boundary("unrelated JUCE nested Panel vtable"
    "${witnesses}000006 V vtable for juce::ConcertinaPanel::PanelSizes::Panel" allow)
expect_boundary("opaque presentation references"
    "${witnesses}000006 W InteractorListener::focusGained(Interactor*)\n000007 T EnvelopeProbe::visit(Panel*, EnvelopeInter2D const*, Interactor&, Initializer const&)\n000008 T EnvelopeInter2D* EnvelopeProbe::current()" allow)
expect_boundary("distinct qualified and longer identifiers"
    "${witnesses}000006 T other::EnvelopeInter2D::adjustAddedLine(VertCube*)\n000007 T PrefixEnvelopeInter2D::init()\n000008 T EnvelopeInter2DExtra::init()" allow)
expect_boundary("semicolon in an unrelated demangled name"
    "${witnesses}000006 t unrelated::operator()() const [clone .example;name]" allow)

foreach(symbol IN ITEMS
        "000006 T EnvelopeInter2D::EnvelopeInter2D(SingletonRepo*)"
        "000006 T EnvelopeInter2D::adjustAddedLine(VertCube*)"
        "000006 T EnvelopeInter2D::~EnvelopeInter2D()"
        "000006 V vtable for EnvelopeInter2D"
        "000006 V typeinfo for EnvelopeInter2D"
        "000006 V typeinfo name for EnvelopeInter2D"
        "000006 T non-virtual thunk to EnvelopeInter2D::~EnvelopeInter2D()"
        "000006 T virtual thunk to EnvelopeInter2D::~EnvelopeInter2D()"
        "000006 T covariant return thunk to EnvelopeInter2D::owner()"
        "000006 V construction vtable for UnrelatedBase-in-EnvelopeInter2D"
        "000006 b guard variable for EnvelopeInter2D::prepare()::state"
        "000006 W void EnvelopeInter2D::prepare<VertCube>(VertCube*)"
        "                 U EnvelopeInter2D::adjustAddedLine(VertCube*)"
        "                 w EnvelopeInter2D::adjustAddedLine(VertCube*)")
    expect_boundary("${symbol}" "${witnesses}${symbol}" "Legacy presentation")
endforeach()
foreach(owner IN ITEMS Panel ZoomPanel Interactor Interactor2D Interactor3D ParameterGroup Initializer
        CycleTestSupport::CycleTestHarness Envelope2D Waveform3D Spectrum3D MorphPanel OscControlPanel)
    expect_boundary("existing forbidden owner ${owner}" "${witnesses}000006 T ${owner}::init()" "Legacy presentation")
endforeach()

expect_boundary("empty stripped output" "" "Missing positive")
expect_boundary("whitespace-only output" " \t\n" "Missing positive")
expect_boundary("nm stripped diagnostic" "nm: stripped-binary: no symbols" "Malformed nm")
expect_boundary("unrelated symbols alone" "000006 T unrelated()" "Missing positive")
foreach(witness IN LISTS witness_lines)
    set(incomplete "${witness_lines}")
    list(REMOVE_ITEM incomplete "${witness}")
    list(JOIN incomplete "\n" incomplete)
    expect_boundary("missing ${witness}" "${incomplete}" "Missing positive")
endforeach()
string(REGEX REPLACE "[0-9A-Fa-f]+ T " "" alternative "${witnesses}")
expect_boundary("witness text without nm records" "${alternative}" "Malformed nm")
string(REPLACE " T " " D " alternative "${witnesses}")
expect_boundary("data cannot witness code" "${alternative}" "Missing positive")
foreach(type IN ITEMS U w)
    string(REGEX REPLACE "[0-9A-Fa-f]+ T " "                 ${type} " alternative "${witnesses}")
    expect_boundary("undefined ${type} witnesses" "${alternative}" "Missing positive")
endforeach()
string(REPLACE "spanFullTime(VertCube&)" "spanFullTime(" alternative "${witnesses}")
expect_boundary("truncated witness name" "${alternative}" "Missing positive")
string(REPLACE " T " " T Unrelated::" alternative "${witnesses}")
expect_boundary("witness names inside other owners" "${alternative}" "Missing positive")
foreach(malformed IN ITEMS
        "unparsed garbage"
        "000006 T "
        "nothex T unrelated()"
        "000006 TT unrelated()"
        "T unrelated()")
    expect_boundary("malformed record ${malformed}" "${witnesses}${malformed}" "Malformed nm")
endforeach()

math(EXPR total "${accepted} + ${rejected}")
message(STATUS "Envelope construction symbol parser: ${total} fixtures passed (${accepted} allowed, ${rejected} rejected)")
