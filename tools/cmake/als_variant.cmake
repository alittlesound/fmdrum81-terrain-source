# Release build or side-by-side test build of one plug-in.
#
# With -DALS_TEST_BUILD=ON the plug-in is built as "<Name>Test" with its own IDs (config.h's ALS_TEST_BUILD
# block), shows up in a DAW as "<Name> (test)" and is installed as <Name>-test next to the released <Name>
# (.github/scripts/install-plugins.*). The internal name has no hyphen: iPlug2 builds the Objective-C class
# prefix from it (OBJC_PREFIX=v<target>), so two copies of the plug-in in one host never share a class.
#
#   include(../tools/cmake/als_variant.cmake)
#   als_variant(Halo HaLT)                 # sets PLUG_TARGET, PLUG_DEFINES, PLUG_FORMATS
#   iplug_add_plugin(${PLUG_TARGET} ... FORMATS ${PLUG_FORMATS} DEFINES ${PLUG_DEFINES})
#   als_variant_plists()                   # macOS: the test build's own Info.plists

option(ALS_TEST_BUILD "Build the side-by-side test version (own IDs, installed as <Name>-test)" OFF)

macro(als_variant name test_id)
  set(ALS_NAME ${name})
  set(ALS_TEST_ID ${test_id})
  if(WIN32)
    set(PLUG_FORMATS VST3 CLAP)              # Windows: no Audio Unit; the standalone app is not shipped
  else()
    set(PLUG_FORMATS APP VST3 CLAP AU)
  endif()
  if(ALS_TEST_BUILD)
    set(PLUG_TARGET ${name}Test)
    set(PLUG_DEFINES ALS_TEST_BUILD)
    list(REMOVE_ITEM PLUG_FORMATS APP)       # no standalone app for test builds (and no <Name>Test.icns)
    message(STATUS "${name}: test build '${name} (test)', ID ${test_id}, target ${PLUG_TARGET}")
  else()
    set(PLUG_TARGET ${name})
    set(PLUG_DEFINES "")
  endif()
endmacro()

function(_als_plist_value text key value out)
  string(REGEX REPLACE "(<key>${key}</key>[ \t\r\n]*<string>)[^<]*(</string>)" "\\1${value}\\2" text "${text}")
  set(${out} "${text}" PARENT_SCOPE)
endfunction()

# macOS test build: copies of resources/<Name>-{VST3,CLAP,AU}-Info.plist with the test build's names and IDs.
# iPlug2 always takes the plists from resources/<target>-..., so the targets are pointed at these instead.
function(als_variant_plists)
  if(NOT APPLE OR NOT ALS_TEST_BUILD)
    return()
  endif()
  set(n ${ALS_NAME})
  set(t ${PLUG_TARGET})
  foreach(fmt VST3 CLAP AU)
    string(TOLOWER ${fmt} lower)
    if(NOT TARGET ${t}-${lower})
      continue()
    endif()
    file(READ "${CMAKE_CURRENT_SOURCE_DIR}/resources/${n}-${fmt}-Info.plist" plist)
    _als_plist_value("${plist}" CFBundleExecutable "${t}" plist)
    _als_plist_value("${plist}" CFBundleName "${t}" plist)
    _als_plist_value("${plist}" NSPrincipalClass "${t}_View" plist)
    _als_plist_value("${plist}" CFBundleSignature "${ALS_TEST_ID}" plist)
    # com.alittlesound.<format>.<id> -> com.alittlesound.<format>.<id>Test (the last part is usually <Name>,
    # but not always: CrunchBaby's is "Crunch")
    string(REGEX REPLACE "(<key>CFBundleIdentifier</key>[ \t\r\n]*<string>[^<]*[^<.])(</string>)" "\\1Test\\2"
      plist "${plist}")
    if(fmt STREQUAL "AU")
      # description and name get " (test)": "alittlesound: JV-2080" -> "alittlesound: JV-2080 (test)" (the name
      # shown can differ from the internal <Name>)
      string(REGEX REPLACE "(<key>description</key>[ \t\r\n]*<string>)([^<]*)(</string>)" "\\1\\2 (test)\\3" plist "${plist}")
      _als_plist_value("${plist}" factoryFunction "${t}_Factory" plist)
      _als_plist_value("${plist}" subtype "${ALS_TEST_ID}" plist)
      string(REGEX REPLACE "(<key>name</key>[ \t\r\n]*<string>[^<]*)(</string>)" "\\1 (test)\\2" plist "${plist}")
    endif()
    string(FIND "${plist}" "<string>${t}</string>" found)
    if(found EQUAL -1 OR NOT plist MATCHES "<key>CFBundleIdentifier</key>[ \t\r\n]*<string>[^<]*Test</string>")
      message(FATAL_ERROR "als_variant_plists: ${n}-${fmt}-Info.plist was not rewritten as expected")
    endif()
    set(out "${CMAKE_CURRENT_BINARY_DIR}/als-test-plists/${t}-${fmt}-Info.plist")
    file(WRITE "${out}" "${plist}")
    set_target_properties(${t}-${lower} PROPERTIES MACOSX_BUNDLE_INFO_PLIST "${out}")
  endforeach()
endfunction()
