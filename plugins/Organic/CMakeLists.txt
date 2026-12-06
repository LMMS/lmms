INCLUDE(BuildPlugin)

BUILD_PLUGIN(organic Organic.cpp Organic.h MOCFILES Organic.h EMBEDDED_RESOURCES *.png)

# The browser build links every plugin into one program, and TripleOscillator has a class of the same name.
IF(LMMS_BUILD_WASM)
	target_compile_definitions(organic PRIVATE OscillatorObject=OrganicOscillatorObject)
ENDIF()
