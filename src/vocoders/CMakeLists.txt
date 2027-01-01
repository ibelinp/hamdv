# The voice modes that aren't part of freedv-backend. See README.md for how to
# add one. Nothing here is downloaded: each mode's source and weights are in
# its own folder.
add_library(fdv_vocoders STATIC
    VoiceMode.cpp
    ModeDetector.cpp
    VoiceCodecReceiveStep.cpp
    VoiceCodecTransmitStep.cpp
)
target_compile_options(fdv_vocoders PRIVATE ${WARNINGS_AS_ERRORS_FLAGS})
target_include_directories(fdv_vocoders PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(fdv_vocoders PUBLIC FreeDVBackend::fdv_audio_pipeline FreeDVBackend::fdv_util)

# Adds the mode in the folder <dir>: <adapter> is its IVoiceCodec, <weights>
# its weights file, and the rest the C sources of its library.
set(FREEDV_VOCODER_WEIGHTS "")
macro(freedv_add_vocoder dir adapter weights)
    add_library(vocoder_${dir} STATIC)
    foreach(_source ${ARGN})
        target_sources(vocoder_${dir} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/${dir}/${_source})
    endforeach()
    target_include_directories(vocoder_${dir} PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/${dir})
    set_target_properties(vocoder_${dir} PROPERTIES C_STANDARD 99 C_EXTENSIONS ON)

    # Several times too slow for real time otherwise, so in debug builds too.
    if(MSVC)
        target_compile_options(vocoder_${dir} PRIVATE /O2 /fp:fast)
    else()
        target_compile_options(vocoder_${dir} PRIVATE -O3 -ffast-math)
    endif()
    if(UNIX)
        target_link_libraries(vocoder_${dir} PUBLIC m)
    endif()

    target_sources(fdv_vocoders PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/${dir}/${adapter})
    target_link_libraries(fdv_vocoders PUBLIC vocoder_${dir})
    list(APPEND FREEDV_VOCODER_WEIGHTS ${CMAKE_CURRENT_SOURCE_DIR}/${dir}/weights/${weights})
endmacro()

freedv_add_vocoder(nora_v2 NoraV2Codec.cpp nora2.bin nora2.c)
freedv_add_vocoder(nora_v1 NoraV1Codec.cpp nora.bin nora.c)
freedv_add_vocoder(pace PaceCodec.cpp pace.bin pace.c net.c)
freedv_add_vocoder(mondrian MondrianCodec.cpp mondrian.bin mondrian.c)
freedv_add_vocoder(escher EscherCodec.cpp escher.bin escher.c)

# PACE is measured, and published, without the shortcuts in arithmetic the
# others are built with.
if(MSVC)
    target_compile_options(vocoder_pace PRIVATE /fp:precise)
else()
    target_compile_options(vocoder_pace PRIVATE -fno-fast-math)
endif()

# N4IP's receiver for RADE V2 (which is transmitted by RADE itself). Its own
# build's settings, as its results have to be exact enough for the test below.
add_library(vocoder_rade_v2_n4ip STATIC
    rade_v2_n4ip/c/rx2.c
    rade_v2_n4ip/c/text.c
    rade_v2_n4ip/c/voice.c
    rade_v2_n4ip/rx/src/rade_bpf.c
    rade_v2_n4ip/rx/src/rade_dsp.c
    rade_v2_n4ip/rx/src/rade_rx_v2.c
    rade_v2_n4ip/rx/src/rade_v2_ofdm.c
)
target_include_directories(vocoder_rade_v2_n4ip PUBLIC rade_v2_n4ip/c PRIVATE rade_v2_n4ip/rx/src)
target_compile_definitions(vocoder_rade_v2_n4ip PRIVATE RADE_NO_OPUS)
set_target_properties(vocoder_rade_v2_n4ip PROPERTIES C_STANDARD 11 C_EXTENSIONS ON)
set(_names ${CMAKE_CURRENT_SOURCE_DIR}/rade_v2_n4ip/names.h)
if(MSVC)
    target_compile_options(vocoder_rade_v2_n4ip PRIVATE /O2 "/FI${_names}")
else()
    target_compile_options(vocoder_rade_v2_n4ip PRIVATE -O3 "SHELL:-include \"${_names}\"")
endif()
if(UNIX)
    target_link_libraries(vocoder_rade_v2_n4ip PUBLIC m)
endif()
target_sources(fdv_vocoders PRIVATE rade_v2_n4ip/RadeV2N4ipReceiver.cpp)
target_link_libraries(fdv_vocoders PUBLIC vocoder_rade_v2_n4ip)
list(APPEND FREEDV_VOCODER_WEIGHTS ${CMAKE_CURRENT_SOURCE_DIR}/rade_v2_n4ip/weights/rade2_n4ip.bin)

# Tells which mode is on the air (see ModeDetector.h). From
# https://github.com/ibelinp/ham-digitalvoice-detector, unchanged.
add_library(dv_detect STATIC dv_detect/dvdetect.c)
target_include_directories(dv_detect PUBLIC dv_detect)
set_target_properties(dv_detect PROPERTIES C_STANDARD 99 C_EXTENSIONS ON)
if(MSVC)
    target_compile_options(dv_detect PRIVATE /O2)
else()
    target_compile_options(dv_detect PRIVATE -O3)
endif()
if(UNIX)
    target_link_libraries(dv_detect PUBLIC m)
endif()
target_link_libraries(fdv_vocoders PRIVATE dv_detect)

# For putting them in the macOS bundle (see ../CMakeLists.txt).
set(FREEDV_VOCODER_WEIGHTS ${FREEDV_VOCODER_WEIGHTS} PARENT_SCOPE)

# Where FreeDV looks for them elsewhere, relative to its executable: the same
# place in the build folder and once installed.
if(NOT APPLE)
    foreach(_weights ${FREEDV_VOCODER_WEIGHTS})
        get_filename_component(_name ${_weights} NAME)
        configure_file(${_weights} ${CMAKE_BINARY_DIR}/share/freedv-gui/vocoders/${_name} COPYONLY)
    endforeach()
    install(FILES ${FREEDV_VOCODER_WEIGHTS} DESTINATION share/freedv-gui/vocoders)
endif(NOT APPLE)

if(UNITTEST)
    # Each library against the reference vectors that come with it.
    macro(DefineVocoderReferenceTest dir source weights)
        add_executable(${source} ${dir}/test/${source}.c)
        target_link_libraries(${source} PRIVATE vocoder_${dir})
        add_test(NAME vocoders_${source} COMMAND ${source}
            ${CMAKE_CURRENT_SOURCE_DIR}/${dir}/weights/${weights} ${CMAKE_CURRENT_SOURCE_DIR}/${dir}/test/testdata)
        freedv_set_test_pass_criteria(vocoders_${source} "PASS")
        # (These programs leave freeing their files to the system.)
        set_tests_properties(vocoders_${source} PROPERTIES ENVIRONMENT "ASAN_OPTIONS=detect_leaks=0")
    endmacro()
    DefineVocoderReferenceTest(nora_v2 test_nora2 nora2.bin)
    DefineVocoderReferenceTest(nora_v1 test_nora nora.bin)
    DefineVocoderReferenceTest(mondrian test_mondrian mondrian.bin)

    DefineFreeDVUnitTest(vocoders VoiceCodecStepTest fdv_vocoders)
    if(WIN32)
        # Not run where it's built: collect_unit_tests puts copies of the
        # files it needs next to it.
        set(_vocoder_test_dir "vocoders")
    else(WIN32)
        set(_vocoder_test_dir "${CMAKE_CURRENT_SOURCE_DIR}")
    endif(WIN32)
    target_compile_definitions(VoiceCodecStepTest PRIVATE VOCODER_SOURCE_DIR="${_vocoder_test_dir}")
endif(UNITTEST)
