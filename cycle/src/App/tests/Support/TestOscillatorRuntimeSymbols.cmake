include("${CMAKE_CURRENT_LIST_DIR}/TestNativeRuntimeSymbols.cmake")

expect_boundary("${witnesses}000003 T OscControlPanel::updateDsp(int, double, bool)" TRUE)
expect_boundary("${witnesses}000003 V vtable for OscControlPanel" TRUE)
expect_boundary("${witnesses}000003 V typeinfo for OscControlPanel" TRUE)
expect_boundary("${witnesses}                 U OscControlPanel::setLengthInSeconds(float)" TRUE)
expect_boundary("${witnesses}000003 T CycleOscillatorDocument::setParameter(int, double, DisplayDelivery)" FALSE)
message(STATUS "Oscillator runtime rejects oscillator panel implementations as well as the existing presentation boundary")
