file(GLOB_RECURSE SOURCES
        "../src/*.cpp"
        "../lib/**/*.cpp"
        "../devices/**/*.cpp"
        "../devices/**/*.c"
        "../tasks/*.cpp"
)

set(INC_DIRS "..")

idf_component_register(
        SRCS ${SOURCES}
        INCLUDE_DIRS ${INC_DIRS}
)