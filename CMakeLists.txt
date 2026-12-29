cmake_minimum_required(VERSION 3.16)
project(malwarium LANGUAGES C CXX)  # C for the vendored qrcodegen (src/core/render/qrcodegen.c)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Portable engine sources (no hardware / SDL dependency). Also pull the vendored
# C sources (Nayuki qrcodegen) so the QR encoder links into the same lib; pio
# auto-globs .c under src/core/, this mirrors that for the host/native build.
file(GLOB_RECURSE CORE_SOURCES CONFIGURE_DEPENDS
     ${CMAKE_SOURCE_DIR}/src/core/*.cpp
     ${CMAKE_SOURCE_DIR}/src/core/*.c)
set(GENERATED_SOURCES ${CMAKE_SOURCE_DIR}/src/generated/assets.cpp)

# The native suite spends its time drawing, and runs five times as fast lightly optimised.
# A build type, or a toolchain's own flags, says otherwise.
if(NOT EMSCRIPTEN AND NOT CMAKE_BUILD_TYPE)
    add_compile_options(-O1)
    # Cutting text to its field is what the screens' snprintf calls are for.
    if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        add_compile_options(-Wno-format-truncation -Wno-stringop-overflow)
        # Clang warns of these unasked, once for every file that sees the header.
        add_compile_options($<$<COMPILE_LANGUAGE:CXX>:-Wsuggest-override>)
    endif()
endif()

# A case that runs on into the next is a forgotten break unless it says [[fallthrough]].
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options($<$<COMPILE_LANGUAGE:CXX>:-Werror=implicit-fallthrough>)
endif()

add_library(malcore STATIC ${CORE_SOURCES} ${GENERATED_SOURCES})
target_include_directories(malcore PUBLIC
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/include)

# --- Web demo (Emscripten) --------------------------------------------------
# emcmake configures this branch. The engine is the same malcore the firmware
# links; MALWARIUM_DEMO is what shuts the slots a browser cannot honour
# (Game::slotLocked, Game::hackerSlotAccessible), and it goes on malcore because they live
# there. src/generated/demo_save.cpp is the baked seed, produced by a NATIVE build
# of gen_demo_save before this tree is configured; see tools/build_web.sh.
if(EMSCRIPTEN)
    target_compile_definitions(malcore PUBLIC MALWARIUM_DEMO)

    add_executable(malwarium_web
        src/platform/web/main_web.cpp
        ${CMAKE_SOURCE_DIR}/src/generated/demo_save.cpp)
    target_link_libraries(malwarium_web PRIVATE malcore)
    set_target_properties(malwarium_web PROPERTIES OUTPUT_NAME "malwarium")

    target_compile_options(malwarium_web PRIVATE -O3)
    target_link_options(malwarium_web PRIVATE
        -O3
        # The atlas alone is ~1.2MB of RGB565, and the engine allocates its
        # framebuffers on top; growth keeps that from being a fixed reservation
        # every visitor downloads the cost of.
        -sALLOW_MEMORY_GROWTH=1
        # The shell page's controls (see main_web.cpp's entry points) plus the
        # runtime helper they are called through.
        -sEXPORTED_FUNCTIONS=['_main','_mal_button','_mal_cycle_ui_mode','_mal_cycle_sound_mode','_mal_sound_mode','_mal_reset_demo','_mal_flush_save']
        # UTF8ToString/stringToNewUTF8 are used by the EM_JS bodies in
        # save_store_web.h; naming them here keeps -O3 from eliminating them.
        -sEXPORTED_RUNTIME_METHODS=['ccall','UTF8ToString','stringToNewUTF8']
        # The page supplies its own canvas and chrome (pages/play/index.html), so
        # emcc emits only the loader + wasm. MODULARIZE hands the page a factory it
        # awaits, rather than a global that races the DOM being ready.
        -sMODULARIZE=1
        -sEXPORT_NAME=Malwarium)
    # The inspection build (tools/build_web.sh --debug): the same engine with a clock
    # the page can stop and step, and hooks to play any gesture on any creature. Never
    # the public demo's, which has no use for them.
    option(MALWARIUM_WEB_DEBUG "Build the web inspection hooks" OFF)
    if(MALWARIUM_WEB_DEBUG)
        target_compile_definitions(malwarium_web PRIVATE MALWARIUM_WEB_DEBUG)
        target_link_options(malwarium_web PRIVATE
            -sEXPORTED_FUNCTIONS=['_main','_mal_button','_mal_cycle_ui_mode','_mal_cycle_sound_mode','_mal_sound_mode','_mal_reset_demo','_mal_flush_save','_mal_dbg_pause','_mal_dbg_speed','_mal_dbg_step','_mal_dbg_beat','_mal_dbg_emote','_mal_dbg_emote_count','_mal_dbg_emote_name','_mal_dbg_emote_length','_mal_dbg_emote_playing','_mal_dbg_emote_beat','_mal_dbg_creature_count','_mal_dbg_creature_id','_mal_dbg_wear'])
    endif()
    return()
endif()

# --- Host preview (SDL2) ----------------------------------------------------
find_package(SDL2 QUIET)
if(NOT SDL2_FOUND)
    # Fall back to sdl2-config (Homebrew ships it even without CMake config).
    find_program(SDL2_CONFIG sdl2-config)
    if(SDL2_CONFIG)
        execute_process(COMMAND ${SDL2_CONFIG} --cflags
                        OUTPUT_VARIABLE SDL2_CFLAGS OUTPUT_STRIP_TRAILING_WHITESPACE)
        execute_process(COMMAND ${SDL2_CONFIG} --libs
                        OUTPUT_VARIABLE SDL2_LIBS OUTPUT_STRIP_TRAILING_WHITESPACE)
        separate_arguments(SDL2_CFLAGS)
    endif()
endif()

if(SDL2_FOUND OR SDL2_CONFIG)
    add_executable(malwarium_host src/platform/host/main.cpp)
    target_link_libraries(malwarium_host PRIVATE malcore)
    if(SDL2_FOUND)
        target_link_libraries(malwarium_host PRIVATE SDL2::SDL2)
    else()
        target_compile_options(malwarium_host PRIVATE ${SDL2_CFLAGS})
        target_link_libraries(malwarium_host PRIVATE ${SDL2_LIBS})
    endif()
else()
    message(WARNING "SDL2 not found: host preview target skipped (tests still build).")
endif()

# --- Headless frame dumper (visual checks / screenshot baselines) -----------
file(GLOB DUMP_SCENES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/tools/dump/*.cpp)
add_executable(dump_frame tools/dump_frame.cpp ${DUMP_SCENES})
target_link_libraries(dump_frame PRIVATE malcore)

# Validates a published manifest with the device's own parser (see the file
# banner). Driven by `make manifest` / `make manifest-check` at the repo root.
add_executable(check_manifest tools/check_manifest.cpp)
target_link_libraries(check_manifest PRIVATE malcore)

# The live state the web 'Pedia is served, for tools/check_pedia_page.py.
add_executable(dump_pedia_state tools/dump_pedia_state.cpp)
target_link_libraries(dump_pedia_state PRIVATE malcore)

# The pages built into the firmware, for tools/check_device_pages.py.
add_executable(dump_device_pages tools/dump_device_pages.cpp)
target_link_libraries(dump_device_pages PRIVATE malcore)

# Every sheet as the engine reads it back, for tools/check_atlas.py. It compiles the atlas
# itself, under the address sanitizer: the packers owe each array a pad byte the reader's
# two-byte window runs into, and a read past the end answers with the right picture anyway.
add_executable(dump_atlas tools/dump_atlas.cpp src/generated/assets.cpp)
target_include_directories(dump_atlas PRIVATE src)
target_compile_options(dump_atlas PRIVATE -fsanitize=address)
target_link_options(dump_atlas PRIVATE -fsanitize=address)

# Style check for the wild-malbeast art spike: renders one malbeast's silhouette plus the
# FX_GLITCH shader's states to a PPM (tools/preview_malbeast.py wraps it to PNG). A
# viewing tool that fails nothing; dump_frame's sibling for a sprite with no screen yet.
add_executable(preview_malbeast tools/preview_malbeast.cpp)
target_link_libraries(preview_malbeast PRIVATE malcore)

# --- Web demo seed ----------------------------------------------------------
# Bakes the wasm demo's starting save by running the engine's own serializer (see
# the file banner). A HOST tool even when the demo it feeds is a wasm build, which
# is why tools/build_web.sh configures a native tree for this before running emcmake.
add_executable(gen_demo_save tools/gen_demo_save.cpp)
target_link_libraries(gen_demo_save PRIVATE malcore)

# --- Native tests -----------------------------------------------------------
enable_testing()
# Globbed: the suite is one gate roster (test_main.cpp) over per-subject units, and
# a new test_<subject>.cpp needs no build edit, the same rule the
# engine sources follow. CONFIGURE_DEPENDS re-globs when a file appears.
file(GLOB MAL_TEST_SOURCES CONFIGURE_DEPENDS test/test_native/*.cpp)
add_executable(mal_tests ${MAL_TEST_SOURCES})
target_link_libraries(mal_tests PRIVATE malcore)
add_test(NAME mal_tests COMMAND mal_tests)

# A source-level gate rather than a unit test, because what it guards is a
# property of the whole tree: every colour reaches the screen through palColor(),
# which is what keeps a theme swap from becoming a sweep through the screens.
find_package(Python3 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    add_test(NAME palette_bindings
             COMMAND ${Python3_EXECUTABLE}
                     ${CMAKE_SOURCE_DIR}/tools/check_palette_bindings.py)
    # Likewise tree-wide: a comment naming a planning card is describing a
    # different card the moment the board is renumbered, and nothing tells the
    # reader. docs/COMMENT_STANDARD.md is the rule; this is its enforceable half.
    add_test(NAME comment_standard
             COMMAND ${Python3_EXECUTABLE}
                     ${CMAKE_SOURCE_DIR}/tools/check_comment_standard.py)
    # The footer hint is centred across the whole canvas, so one character too many
    # is cut at BOTH ends, including the leading button letter. Source-level for the
    # same reason the two above are: the hints are literals spread over every screen,
    # and a native test would have to keep a second copy of the list.
    add_test(NAME hint_bands
             COMMAND ${Python3_EXECUTABLE}
                     ${CMAKE_SOURCE_DIR}/tools/check_hint_bands.py)
    # Every PNG under assets/ is linked into flash whether or not anything draws it, so
    # art landed ahead of its content costs flash with no failing build to say so.
    add_test(NAME orphan_assets
             COMMAND ${Python3_EXECUTABLE}
                     ${CMAKE_SOURCE_DIR}/tools/check_orphan_assets.py)
    # The packer is Python and the unpacker is C++, so neither can vouch for the pair.
    add_test(NAME atlas
             COMMAND ${Python3_EXECUTABLE}
                     ${CMAKE_SOURCE_DIR}/tools/check_atlas.py)
    # One silhouette ink a creature sheet, and nothing cut off at its frame edge. The
    # tool's --fix sweeps the first; the second has to be redrawn.
    add_test(NAME outline
             COMMAND ${Python3_EXECUTABLE}
                     ${CMAKE_SOURCE_DIR}/tools/check_outline.py)
    # A gate written but never added to the roster doesn't run, and a green suite
    # says nothing about it. The compiler catches the other direction on its own.
    add_test(NAME test_roster
             COMMAND ${Python3_EXECUTABLE}
                     ${CMAKE_SOURCE_DIR}/tools/check_test_roster.py)
    # A guide or a comment sends a reader to a name, and prose compiles whatever it says.
    # This fails when a constant, member, call or file they cite is not in the code.
    add_test(NAME cited_names
             COMMAND ${Python3_EXECUTABLE}
                     ${CMAKE_SOURCE_DIR}/tools/check_names.py)
    # Which releases may land and which builds may deploy. The workflows that ask only run
    # after a release is pushed, which is too late to learn that the answer is wrong.
    add_test(NAME release_tools
             COMMAND ${Python3_EXECUTABLE}
                     ${CMAKE_SOURCE_DIR}/tools/test_release_tools.py)
    # What tools/break_rules.py breaks, and the list rules.yml keeps from one release to the next.
    add_test(NAME break_rules
             COMMAND ${Python3_EXECUTABLE}
                     ${CMAKE_SOURCE_DIR}/tools/test_break_rules.py)
    # The Worm line's sheets are generated, and the generator owns them: a hand edit
    # to a committed PNG is a change nothing can reproduce, so the next run of the
    # tool silently reverts it. This fails instead, and names the command that fixes
    # it. Costs nothing when no worm-line art has moved.
    add_test(NAME worm_art_recipes
             COMMAND ${Python3_EXECUTABLE}
                     ${CMAKE_SOURCE_DIR}/tools/gen_worm_art.py --check)
    # The wild malbeasts are generated the same way and for the same reason: the
    # recipe in gen_malbeast_art.py is the art, and a hand edit to a committed sheet is
    # one the next run reverts. Names the regenerating command when it fails.
    add_test(NAME malbeast_art_recipes
             COMMAND ${Python3_EXECUTABLE}
                     ${CMAKE_SOURCE_DIR}/tools/gen_malbeast_art.py --check)
    # The achievement glyphs are generated for the same reason the worm sheets are,
    # plus one of its own: the board's whole readability claim is that a row's RUNG is
    # visible before its name is (one motif, a countable tally), and that is a property
    # of the SET. A hand-retouched glyph passes every other gate here and quietly breaks
    # the grid, so this is what notices.
    add_test(NAME ach_icons
             COMMAND ${Python3_EXECUTABLE}
                     ${CMAKE_SOURCE_DIR}/tools/gen_ach_icons.py --check)
    # Local, because CI cannot check the file that starts CI: an unparseable
    # workflow completes in zero seconds with no jobs and no logs, so the tier
    # simply stops running and nothing says so. Skips itself without PyYAML.
    add_test(NAME workflows_parse
             COMMAND ${Python3_EXECUTABLE}
                     ${CMAKE_SOURCE_DIR}/tools/check_workflows.py)
endif()
