cmake_minimum_required(VERSION 3.20)
if(APPLE)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Build universal binary for macOS" FORCE)
endif()
project(kekdraw VERSION 0.9.0 LANGUAGES CXX)
if(APPLE)
  enable_language(OBJCXX)
endif()

#  External libraries
set(EXTLIBS "$ENV{HOME}/Development/wxMyProjects/extlibs")
if(CMAKE_CROSSCOMPILING AND WIN32)
  set(EXTLIBS "$ENV{HOME}/Development/wxMyProjects/extlibs-cross")
elseif(WIN32)
  set(EXTLIBS "$ENV{USERPROFILE}/Development/wxMyProjects/extlibs")
endif()

#  wxWidgets setup
set(wxWidgets_CONFIG_EXECUTABLE "${EXTLIBS}/bin/wx-config")
if(WIN32 AND MINGW AND NOT CMAKE_CROSSCOMPILING AND NOT MSYS)
  # The MinGW wxWidgets install uses the wx-config layout, not the native
  # Windows layout expected by FindwxWidgets.
  set(MSYS TRUE)
  set(_KEKDRAW_SET_MSYS_FOR_WXWIDGETS TRUE)
endif()
find_package(wxWidgets REQUIRED COMPONENTS core base)
if(_KEKDRAW_SET_MSYS_FOR_WXWIDGETS)
  find_program(_KEKDRAW_CYGPATH_EXECUTABLE cygpath REQUIRED)
  set(_wxWidgets_NATIVE_LIBRARIES)
  foreach(_wxWidgets_LIBRARY IN LISTS wxWidgets_LIBRARIES)
    set(_wxWidgets_LIBRARY_PATH "")
    set(_wxWidgets_LIBRARY_PREFIX "")
    if(_wxWidgets_LIBRARY MATCHES "^-L(/[^ ]+)$")
      set(_wxWidgets_LIBRARY_PATH "${CMAKE_MATCH_1}")
      set(_wxWidgets_LIBRARY_PREFIX "-L")
    elseif(_wxWidgets_LIBRARY MATCHES "^(/[^ ]+)$")
      set(_wxWidgets_LIBRARY_PATH "${_wxWidgets_LIBRARY}")
    endif()
    if(_wxWidgets_LIBRARY_PATH)
      execute_process(
        COMMAND "${_KEKDRAW_CYGPATH_EXECUTABLE}" -w "${_wxWidgets_LIBRARY_PATH}"
        OUTPUT_VARIABLE _wxWidgets_LIBRARY_PATH
        OUTPUT_STRIP_TRAILING_WHITESPACE
        RESULT_VARIABLE _wxWidgets_CYGPATH_RESULT
      )
      if(NOT _wxWidgets_CYGPATH_RESULT EQUAL 0)
        message(FATAL_ERROR "Could not convert wxWidgets library path: ${_wxWidgets_LIBRARY}")
      endif()
      file(TO_CMAKE_PATH "${_wxWidgets_LIBRARY_PATH}" _wxWidgets_LIBRARY_PATH)
      list(APPEND _wxWidgets_NATIVE_LIBRARIES
        "${_wxWidgets_LIBRARY_PREFIX}${_wxWidgets_LIBRARY_PATH}")
    else()
      list(APPEND _wxWidgets_NATIVE_LIBRARIES "${_wxWidgets_LIBRARY}")
    endif()
  endforeach()
  set(wxWidgets_LIBRARIES "${_wxWidgets_NATIVE_LIBRARIES}")
  unset(MSYS)
  unset(_KEKDRAW_SET_MSYS_FOR_WXWIDGETS)
endif()
include(UsewxWidgets)

#  Allow use of pkgconfig
find_package(PkgConfig REQUIRED)
if(CMAKE_HOST_WIN32)
  set(ENV{PKG_CONFIG_PATH} "${EXTLIBS}/lib/pkgconfig;$ENV{PKG_CONFIG_PATH}")
else()
  set(ENV{PKG_CONFIG_PATH} "${EXTLIBS}/lib/pkgconfig:$ENV{PKG_CONFIG_PATH}")
endif()

#  We will use wxPdfDocument
pkg_check_modules(WXPDFDOC REQUIRED IMPORTED_TARGET wxpdfdoc)

#  We will use cairo directly (for font metrics) on GTK
if(UNIX AND NOT APPLE)
pkg_check_modules(GTK3 REQUIRED IMPORTED_TARGET gtk+-3.0)
pkg_check_modules(CAIRO REQUIRED cairo)
pkg_check_modules(PANGOCAIRO REQUIRED pangocairo)
endif()

#  Sources
set(SOURCES
  src/Common.cpp
  src/MyApp.cpp
  src/MyGeometry.cpp
  src/MyStyledTextEdit.cpp
  src/MyOwnerDrawnComboBox.cpp
  src/MyGraphicsContext.cpp
  src/MySVGGraphicsContext.cpp
  src/MyPDFGraphicsContext.cpp
  src/MyColorDialog.cpp
  src/CObject.cpp
  src/Atom.cpp
  src/Bond.cpp
  src/Line.cpp
  src/Caption.cpp
  src/CArc.cpp
  src/Modifier.cpp
  src/Image.cpp
  src/RectShape.cpp
  src/Curve.cpp
  src/ImageTrimToolSet.cpp
  src/ImageExportSettings.cpp
  src/DocumentManager.cpp
  src/DocumentPrintout.cpp
  src/Document.cpp
  src/UndoManager.cpp
  src/Controller.cpp
  src/Canvas.cpp
  src/MyBitmapButton.cpp
  src/ToolSet.cpp
  src/BondToolSet.cpp
  src/LabelToolSet.cpp
  src/ModifierToolSet.cpp
  src/RingToolSet.cpp
  src/LassoToolSet.cpp
  src/LineToolSet.cpp
  src/ArcToolSet.cpp
  src/RectShapeToolSet.cpp
  src/CurveToolSet.cpp
  src/CaptionToolSet.cpp
  src/EraserToolSet.cpp
  src/InfoNotebook.cpp
  wxpdfdoc/src/pdfcffdecoder.cpp
  wxpdfdoc/src/pdffontsubsetcff.cpp
)
if(APPLE)
  list(APPEND SOURCES src/MyStyledTextEditCocoa.mm)
endif()

#  Build instruction for executables
if(APPLE)
  add_executable(FirstApp MACOSX_BUNDLE ${SOURCES})
elseif(WIN32)
  list(APPEND SOURCES src/MyApp.rc)
  add_executable(FirstApp WIN32 ${SOURCES})
  target_compile_options(FirstApp PRIVATE "-Wa,-mbig-obj")
  target_link_options(FirstApp PRIVATE "-static-libgcc" "-static-libstdc++")
  target_link_libraries(FirstApp PRIVATE imm32)
else()
  add_executable(FirstApp ${SOURCES})
  target_link_libraries(FirstApp PRIVATE PkgConfig::GTK3)
  target_include_directories(FirstApp PRIVATE ${CAIRO_INCLUDE_DIRS})
  target_include_directories(FirstApp PRIVATE ${PANGOCAIRO_INCLUDE_DIRS})
  target_link_libraries(FirstApp PRIVATE ${CAIRO_LIBRARIES})
  target_link_libraries(FirstApp PRIVATE ${PANGOCAIRO_LIBRARIES})
  target_compile_options(FirstApp PRIVATE ${CAIRO_CFLAGS_OTHER})
endif()

#  Configure some header files
configure_file(src/version.h.in "${CMAKE_CURRENT_BINARY_DIR}/version.h")
target_include_directories(FirstApp PUBLIC "${CMAKE_CURRENT_BINARY_DIR}")

target_include_directories(FirstApp PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/wxpdfdoc)

#  Compile flags
target_compile_features(FirstApp PUBLIC cxx_std_17)
target_link_libraries(FirstApp PRIVATE PkgConfig::WXPDFDOC)
target_link_libraries(FirstApp PRIVATE ${wxWidgets_LIBRARIES})
# Specify that WXPDFDOC is dependent on wxWidgets libraries
target_link_libraries(PkgConfig::WXPDFDOC INTERFACE ${wxWidgets_LIBRARIES})

target_include_directories(FirstApp PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

#  Application name
set_target_properties(FirstApp PROPERTIES OUTPUT_NAME "KekDraw")

#  Handle Runtime Assets (For local debugging/running)
#  TODO: consider handling of icon file for Linux target
set(RESOURCE_DIRS images doc licenses)
if(APPLE)
  foreach(DIRNAME ${RESOURCE_DIRS})
    file(GLOB_RECURSE RESOURCE_FILES "${CMAKE_CURRENT_SOURCE_DIR}/${DIRNAME}/*")
    set_source_files_properties(${RESOURCE_FILES} PROPERTIES 
      MACOSX_PACKAGE_LOCATION "Resources/${DIRNAME}")
    target_sources(FirstApp PRIVATE ${RESOURCE_FILES})
  endforeach()
  set(ICON_FILE "${CMAKE_CURRENT_SOURCE_DIR}/icons/KekDraw.icns")
  target_sources(FirstApp PRIVATE "${ICON_FILE}")
  set_source_files_properties("${ICON_FILE}" PROPERTIES
    MACOSX_PACKAGE_LOCATION "Resources")
  configure_file("${CMAKE_CURRENT_SOURCE_DIR}/src/Info.plist.in"
    "${CMAKE_CURRENT_BINARY_DIR}/Info.plist")
  set_target_properties(FirstApp PROPERTIES
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_BINARY_DIR}/Info.plist")
else()
  set(RESOURCE_FOLDER $<TARGET_FILE_DIR:FirstApp>)
  foreach(DIRNAME ${RESOURCE_DIRS})
    add_custom_command(TARGET FirstApp POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
        ${CMAKE_CURRENT_SOURCE_DIR}/${DIRNAME} ${RESOURCE_FOLDER}/${DIRNAME})
  endforeach()
endif()

#  Installation rules (What actually goes into the ZIP archive)
# Install the executable/app bundle
install(TARGETS FirstApp
    BUNDLE DESTINATION .  #  Put .app in the root of the ZIP
    RUNTIME DESTINATION . #  Put .exe in the root of the ZIP
)
# Install the resource folder (macOS handles it inside the Bundle)
if(NOT APPLE)
  foreach(DIRNAME ${RESOURCE_DIRS})
    install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/${DIRNAME}"
      DESTINATION . # Put ${DIRNAME} next to .exe
    )
  endforeach()
endif()

#  Configure CPack
set(CPACK_PACKAGE_NAME "KekDraw")
set(CPACK_PACKAGE_VENDOR "io.github.toshinagata")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_GENERATOR "ZIP")
if(APPLE)
  set(CPACK_INCLUDE_TOPLEVEL_DIRECTORY OFF)
  #  Mac users may be happier with "Mac" than "Darwin"
  set(CPACK_PACKAGE_FILE_NAME "${CPACK_PACKAGE_NAME}-${CPACK_PACKAGE_VERSION}-Mac")
endif()

# This must be included LAST
include(CPack)

# Custom target for automatic packaging after successful release build
if(CMAKE_BUILD_TYPE STREQUAL "Release")
  add_custom_target(auto_package ALL
    COMMAND ${CMAKE_CPACK_COMMAND}
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
    COMMENT "Automatically running CPack after Release build..."
  )
  add_dependencies(auto_package FirstApp)
endif()
