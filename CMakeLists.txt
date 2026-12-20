cmake_minimum_required(VERSION 3.20)
if(APPLE)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Build universal binary for macOS" FORCE)
endif()
project(kekdraw VERSION 0.9.1 LANGUAGES C CXX)
if(APPLE)
  enable_language(OBJCXX)
endif()
set(CMAKE_CXX_STANDARD 17)

#  Update doc/index.html version info
foreach(LANG en ja)
  set(INDEX_HTML "${CMAKE_CURRENT_SOURCE_DIR}/docs/doc/${LANG}/index.html")
  file(READ "${INDEX_HTML}" HTML_CONTENT)
  string(REGEX REPLACE
    ">Version [0-9]+\\.[0-9]+\\.[0-9]+</p>"
    ">Version ${PROJECT_VERSION}</p>"
    HTML_CONTENT "${HTML_CONTENT}"
  )
  file(WRITE "${INDEX_HTML}" "${HTML_CONTENT}")
endforeach()

#  External libraries
set(EXTLIBS "${CMAKE_CURRENT_SOURCE_DIR}/../extlibs")

# Optional fallback to local extlibs folder if CMAKE_PREFIX_PATH wasn't passed on the CLI.
if(NOT DEFINED CMAKE_PREFIX_PATH)
  set(CMAKE_PREFIX_PATH ${EXTLIBS})
endif()

#  wxWidgets setup
#  Use "Release" build library for debug build
set(CMAKE_MAP_IMPORTED_CONFIG_DEBUG Release RelWithDebInfo "")
find_package(wxWidgets CONFIG REQUIRED)

find_package(PkgConfig REQUIRED)
if(UNIX AND NOT APPLE)
  pkg_check_modules(GTK3 REQUIRED IMPORTED_TARGET gtk+-3.0)
  pkg_check_modules(CAIRO REQUIRED cairo)
  pkg_check_modules(PANGOCAIRO REQUIRED pangocairo)
  pkg_check_modules(FONTCONFIG REQUIRED IMPORTED_TARGET fontconfig)
endif()

#  wxPdfDocument setup
pkg_check_modules(WXPDFDOC REQUIRED wxpdfdoc)
find_library(WXPDFDOC_LIBRARY
  NAMES ${WXPDFDOC_LIBRARIES}
  HINTS ${WXPDFDOC_LIBRARY_DIRS}
  REQUIRED)
add_library(wxpdfdoc_external UNKNOWN IMPORTED)
set_target_properties(wxpdfdoc_external PROPERTIES
  IMPORTED_LOCATION "${WXPDFDOC_LIBRARY}")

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
target_include_directories(FirstApp PRIVATE ${EXTLIBS}/include)
target_include_directories(FirstApp PRIVATE ${WXPDFDOC_INCLUDE_DIRS})

if(CMAKE_BUILD_TYPE STREQUAL "Release")
  if(APPLE)
    set(STRIP_OPTIONS "-S" "-x")
  else()
    set(STRIP_OPTIONS "--strip-all")
  endif()
  add_custom_command(TARGET FirstApp POST_BUILD
    COMMAND "${CMAKE_STRIP}" ${STRIP_OPTIONS} "$<TARGET_FILE:FirstApp>"
    COMMENT "Stripping release executable"
    VERBATIM)
endif()

#  Configure some header files
configure_file(src/version.h.in "${CMAKE_CURRENT_BINARY_DIR}/version.h")
target_include_directories(FirstApp PUBLIC "${CMAKE_CURRENT_BINARY_DIR}")

#  Compile flags
target_compile_features(FirstApp PUBLIC cxx_std_17)
target_link_libraries(FirstApp PRIVATE wxpdfdoc_external wx::core wx::xml wx::base wx::net)
if(UNIX AND NOT APPLE)
  target_link_libraries(FirstApp PRIVATE PkgConfig::FONTCONFIG)
endif()

find_program(XGETTEXT_EXECUTABLE xgettext)
find_program(MSGMERGE_EXECUTABLE msgmerge)
find_program(MSGFMT_EXECUTABLE msgfmt)

file(GLOB_RECURSE I18N_SOURCES
  RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/*.h"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/*.mm")
list(FILTER I18N_SOURCES EXCLUDE REGEX "src/_[^/]*\\.[^/]*$")

set(I18N_POT "${CMAKE_CURRENT_SOURCE_DIR}/locale/kekdraw.pot")
set(I18N_EN_PO "${CMAKE_CURRENT_SOURCE_DIR}/locale/en/kekdraw.po")
set(I18N_JA_PO "${CMAKE_CURRENT_SOURCE_DIR}/locale/ja/kekdraw.po")

if(XGETTEXT_EXECUTABLE AND MSGMERGE_EXECUTABLE)
  add_custom_target(update-po
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_SOURCE_DIR}/locale/en" "${CMAKE_CURRENT_SOURCE_DIR}/locale/ja"
    COMMAND "${XGETTEXT_EXECUTABLE}" --from-code=UTF-8 --keyword=_ --keyword=wxTRANSLATE --add-comments
            --output="${I18N_POT}" ${I18N_SOURCES}
    COMMAND "${MSGMERGE_EXECUTABLE}" --backup=none --update "${I18N_EN_PO}" "${I18N_POT}"
    COMMAND "${MSGMERGE_EXECUTABLE}" --backup=none --update "${I18N_JA_PO}" "${I18N_POT}"
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    COMMENT "Updating POT and PO translation catalogs")
else()
  add_custom_target(update-po
    COMMAND "${CMAKE_COMMAND}" -E echo_error
            "xgettext and msgmerge are required to update translation catalogs")
endif()

if(NOT XGETTEXT_EXECUTABLE OR NOT MSGMERGE_EXECUTABLE OR NOT MSGFMT_EXECUTABLE)
  message(FATAL_ERROR "xgettext, msgmerge, and msgfmt are required for Release translation builds")
endif()

if(APPLE)
  set(LOCALE_TARGET_DIR "$<TARGET_BUNDLE_DIR:FirstApp>/Contents/Resources/locale")
else()
  set(LOCALE_TARGET_DIR "$<TARGET_FILE_DIR:FirstApp>/locale")
endif()

add_custom_target(translations ALL
  COMMAND "${CMAKE_COMMAND}" -E make_directory
          "${CMAKE_CURRENT_BINARY_DIR}/locale/en/LC_MESSAGES"
          "${CMAKE_CURRENT_BINARY_DIR}/locale/ja/LC_MESSAGES"
  COMMAND "${XGETTEXT_EXECUTABLE}" --from-code=UTF-8 --keyword=_ --keyword=wxTRANSLATE --add-comments
          --output="${I18N_POT}" ${I18N_SOURCES}
  COMMAND "${MSGMERGE_EXECUTABLE}" --backup=none --update "${I18N_EN_PO}" "${I18N_POT}"
  COMMAND "${MSGMERGE_EXECUTABLE}" --backup=none --update "${I18N_JA_PO}" "${I18N_POT}"
  COMMAND "${MSGFMT_EXECUTABLE}" --check --output-file="${CMAKE_CURRENT_BINARY_DIR}/locale/en/LC_MESSAGES/kekdraw.mo" "${I18N_EN_PO}"
  COMMAND "${MSGFMT_EXECUTABLE}" --check --output-file="${CMAKE_CURRENT_BINARY_DIR}/locale/ja/LC_MESSAGES/kekdraw.mo" "${I18N_JA_PO}"
  COMMAND "${CMAKE_COMMAND}" -E make_directory
          "${LOCALE_TARGET_DIR}/en/LC_MESSAGES"
          "${LOCALE_TARGET_DIR}/ja/LC_MESSAGES"
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different
          "${CMAKE_CURRENT_BINARY_DIR}/locale/en/LC_MESSAGES/kekdraw.mo"
          "${LOCALE_TARGET_DIR}/en/LC_MESSAGES/kekdraw.mo"
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different
          "${CMAKE_CURRENT_BINARY_DIR}/locale/ja/LC_MESSAGES/kekdraw.mo"
          "${LOCALE_TARGET_DIR}/ja/LC_MESSAGES/kekdraw.mo"
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
  COMMENT "Generating gettext translation catalogs")
add_dependencies(translations FirstApp)

target_include_directories(FirstApp PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

#  Application name
set_target_properties(FirstApp PROPERTIES OUTPUT_NAME "KekDraw")

#  Handle Runtime Assets (For local debugging/running)
#  TODO: consider handling of icon file for Linux target
set(RESOURCE_DIRS images docs licenses locale)
if(APPLE)
  foreach(DIRNAME ${RESOURCE_DIRS})
    file(GLOB_RECURSE RESOURCE_FILES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/${DIRNAME}/*")
    list(FILTER RESOURCE_FILES EXCLUDE REGEX ".*\\.DS_Store$")
    foreach(RESOURCE_FILE ${RESOURCE_FILES})
      file(RELATIVE_PATH RESOURCE_RELATIVE_PATH "${CMAKE_CURRENT_SOURCE_DIR}" "${RESOURCE_FILE}")
      get_filename_component(RESOURCE_RELATIVE_DIR "${RESOURCE_RELATIVE_PATH}" DIRECTORY)
      set_source_files_properties("${RESOURCE_FILE}" PROPERTIES
        MACOSX_PACKAGE_LOCATION "Resources/${RESOURCE_RELATIVE_DIR}")
    endforeach()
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
      COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_CURRENT_SOURCE_DIR}/${DIRNAME} ${RESOURCE_FOLDER}/${DIRNAME})
  endforeach()
endif()

#  Installation rules (What actually goes into the ZIP archive)
if(WIN32)
  install(TARGETS FirstApp RUNTIME DESTINATION . )
  foreach(DIRNAME ${RESOURCE_DIRS})
    install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/${DIRNAME}"
      DESTINATION . )
  endforeach()
  install(DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/locale" DESTINATION .)
elseif(APPLE)
  install(TARGETS FirstApp BUNDLE DESTINATION . )
elseif(UNIX)
  # Install rules are relative to the prefix passed by the AppImage target
  # (AppDir/usr), following the standard AppDir usr/bin and usr/share layout.
  install(TARGETS FirstApp RUNTIME DESTINATION bin)
  foreach(DIRNAME images docs licenses)
    install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/${DIRNAME}"
      DESTINATION share/KekDraw)
  endforeach()
  install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/locale/en/LC_MESSAGES/kekdraw.mo"
    DESTINATION share/KekDraw/locale/en/LC_MESSAGES)
  install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/locale/ja/LC_MESSAGES/kekdraw.mo"
    DESTINATION share/KekDraw/locale/ja/LC_MESSAGES)
  # linuxdeploy expects desktop integration files at their standard locations
  # and creates AppRun when assembling the AppDir.
  install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/linux/kekdraw.desktop"
    DESTINATION share/applications)
  install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/icons/KekDraw256.png"
    DESTINATION share/icons/hicolor/256x256/apps)
endif()

option(BUILD_APPIMAGE "Build a Linux AppImage after the Release build" OFF)
if(UNIX AND NOT APPLE AND BUILD_APPIMAGE)
  find_program(LINUXDEPLOY_EXECUTABLE
    NAMES linuxdeploy linuxdeploy-x86_64.AppImage)

  set(APPIMAGE_APPDIR "${CMAKE_CURRENT_BINARY_DIR}/AppDir")
  set(APPIMAGE_OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/KekDraw-${CMAKE_SYSTEM_PROCESSOR}.AppImage")

  if(LINUXDEPLOY_EXECUTABLE)
    add_custom_target(appimage ALL
      COMMAND "${CMAKE_COMMAND}" -E remove_directory "${APPIMAGE_APPDIR}"
      COMMAND "${CMAKE_COMMAND}" -E make_directory "${APPIMAGE_APPDIR}/usr"
      # Install into AppDir/usr so binaries land in AppDir/usr/bin, icons in AppDir/usr/share/icons, etc.
      COMMAND "${CMAKE_COMMAND}" --install "${CMAKE_CURRENT_BINARY_DIR}" --prefix "${APPIMAGE_APPDIR}/usr"
      # Run linuxdeploy with the GTK plugin and output directly to an AppImage
      COMMAND "${CMAKE_COMMAND}" -E env
              "ARCH=${CMAKE_SYSTEM_PROCESSOR}"
              "OUTPUT=${APPIMAGE_OUTPUT}"
              "DEPLOY_GTK_VERSION=3"
              "${LINUXDEPLOY_EXECUTABLE}" --appimage-extract-and-run
              --appdir "${APPIMAGE_APPDIR}"
              --executable "${APPIMAGE_APPDIR}/usr/bin/KekDraw"
              --desktop-file "${APPIMAGE_APPDIR}/usr/share/applications/kekdraw.desktop"
              --icon-file "${APPIMAGE_APPDIR}/usr/share/icons/hicolor/256x256/apps/KekDraw256.png"
              --plugin gtk
              --output appimage
      BYPRODUCTS "${APPIMAGE_OUTPUT}"
      DEPENDS FirstApp translations
      WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
      COMMENT "Building KekDraw AppImage in ${APPIMAGE_OUTPUT}")
  else()
    add_custom_target(appimage
      COMMAND "${CMAKE_COMMAND}" -E echo
              "linuxdeploy is unavailable outside the kekdraw-ubuntu22 Docker image"
      COMMENT "AppImage packaging requires the kekdraw-ubuntu22 Docker environment")
  endif()
if(FALSE)
  find_program(APPIMAGETOOL_EXECUTABLE
    NAMES appimagetool appimagetool-x86_64.AppImage)

  set(APPIMAGE_APPDIR "${CMAKE_CURRENT_BINARY_DIR}/AppDir")
  set(APPIMAGE_OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/KekDraw-x86_64.AppImage")
  if(APPIMAGETOOL_EXECUTABLE)
    add_custom_target(appimage ALL
      COMMAND "${CMAKE_COMMAND}" -E remove_directory "${APPIMAGE_APPDIR}"
      COMMAND "${CMAKE_COMMAND}" -E make_directory "${APPIMAGE_APPDIR}"
      COMMAND "${CMAKE_COMMAND}" --install "${CMAKE_CURRENT_BINARY_DIR}" --prefix "${APPIMAGE_APPDIR}"
      COMMAND "${CMAKE_COMMAND}" -E env "ARCH=x86_64"
              "${APPIMAGETOOL_EXECUTABLE}" --appimage-extract-and-run
              "${APPIMAGE_APPDIR}" "${APPIMAGE_OUTPUT}"
      BYPRODUCTS "${APPIMAGE_OUTPUT}"
      DEPENDS FirstApp translations
      WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
      COMMENT "Building KekDraw AppImage in ${APPIMAGE_OUTPUT}")
  else()
    add_custom_target(appimage
      COMMAND "${CMAKE_COMMAND}" -E echo_error
              "appimagetool is unavailable outside the kekdraw-ubuntu22 Docker image"
      COMMENT "AppImage packaging requires the kekdraw-ubuntu22 Docker environment")
  endif()
endif()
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
  add_dependencies(auto_package translations)
endif()
