# SDNReverb DSP tests: plain C++, no iPlug2 dependency.
add_library(SDNReverbDsp STATIC
  ../src/dsp/AttenuationEq.cpp
  ../src/dsp/Fdn.cpp
  ../src/dsp/Sdn.cpp
  ../src/dsp/ReverbEngine.cpp
  ../src/dsp/ReflectionEq.cpp
  ../src/dsp/EarlyReflections.cpp
  ../src/dsp/EarlyDiffuse.cpp
  ../src/dsp/ParametricEq.cpp
)
target_include_directories(SDNReverbDsp PUBLIC ../src)
target_compile_features(SDNReverbDsp PUBLIC cxx_std_17)
if(MSVC)
  target_compile_options(SDNReverbDsp PRIVATE /W4 /fp:fast)
endif()

add_executable(SDNReverbTests DspTests.cpp TestFramework.h)
target_link_libraries(SDNReverbTests PRIVATE SDNReverbDsp)

add_test(NAME SDNReverbTests COMMAND SDNReverbTests)
