if(MSVC)
    add_compile_options(-EHsc)
    add_definitions(-D_HAS_EXCEPTIONS=1)
endif()

otr_module(executable EXECUTABLE BIN)

set_target_properties(opentrack-executable PROPERTIES
    SUFFIX "${opentrack-binary-suffix}"
    OUTPUT_NAME "opentrack"
    PREFIX ""
)

set_source_files_properties(resources.rc OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/opentrack.ico")

if(APPLE)
    set_source_files_properties(appnap_mac.mm PROPERTIES COMPILE_FLAGS "-fno-objc-arc")
    target_sources(${self} PRIVATE appnap_mac.mm)
endif()

target_link_libraries(${self} PRIVATE
    opentrack-user-interface
    opentrack-input
    opentrack-logic
    opentrack-migration
    opentrack-spline
    opentrack-pose-widget
    opentrack-head-test
    opentrack-version
    opentrack-video
)

if(APPLE)
    target_link_libraries(${self} PRIVATE "-framework Foundation")
endif()

# Trackhat: turns off USB selective suspend for the TrackHat sensor (run by the installer; also in the portable zip).
# See docs/trackhat/USB-POWER.md.
if(WIN32)
    install(FILES "${CMAKE_SOURCE_DIR}/installer/usb-power.ps1" DESTINATION "${opentrack-bin}")
endif()
