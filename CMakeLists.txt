cmake_minimum_required(VERSION 3.16)
project(lomiri-system-settings-extras LANGUAGES CXX)

include(GNUInstallDirs)
set(CMAKE_AUTOMOC ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt5 REQUIRED COMPONENTS Concurrent Core DBus Qml)
find_package(PkgConfig REQUIRED)
pkg_check_modules(APPS REQUIRED IMPORTED_TARGET snapd-qt-2 trust-store gio-2.0)
find_program(MSGFMT msgfmt REQUIRED)

set(DOMAIN lomiri-system-settings-extras)
# Where Lomiri System Settings finds plugin manifests, plugin pages and the
# private QML modules it adds to the import path.
set(MANIFEST_DIR ${CMAKE_INSTALL_DATADIR}/lomiri-system-settings)
set(PAGE_DIR ${MANIFEST_DIR}/qml-plugins)
set(PRIVATE_MODULE_DIR ${CMAKE_INSTALL_LIBDIR}/lomiri-system-settings/private)

# Pages: plugins/<name>/<name>.settings and plugins/<name>/*.qml
foreach(page app-permissions)
    install(FILES plugins/${page}/${page}.settings DESTINATION ${MANIFEST_DIR})
    file(GLOB qml plugins/${page}/*.qml plugins/${page}/*.js)
    install(FILES ${qml} DESTINATION ${PAGE_DIR}/${page})
endforeach()

# T70.Apps: the permissions of click apps, snaps and Flatpak apps.
add_library(t70apps MODULE
    modules/T70/Apps/plugin.cpp
    modules/T70/Apps/apppermissions.cpp
)
target_link_libraries(t70apps PRIVATE Qt5::Concurrent Qt5::Core Qt5::DBus Qt5::Qml PkgConfig::APPS)
install(TARGETS t70apps DESTINATION ${PRIVATE_MODULE_DIR}/T70/Apps)
install(FILES modules/T70/Apps/qmldir DESTINATION ${PRIVATE_MODULE_DIR}/T70/Apps)

# T70.System: the location service's Wi-Fi and cell network positioning,
# which System Settings' Location page offers. (Each network's settings are
# System Settings' own Wi-Fi, Ethernet and Cellular pages.)
add_library(t70system MODULE
    modules/T70/System/plugin.cpp
    modules/T70/System/systemsettings.cpp
)
target_link_libraries(t70system PRIVATE Qt5::Core Qt5::DBus Qt5::Qml)
install(TARGETS t70system DESTINATION ${PRIVATE_MODULE_DIR}/T70/System)
install(FILES modules/T70/System/qmldir DESTINATION ${PRIVATE_MODULE_DIR}/T70/System)

# Settings of the extras' own (stay awake while charging, a switch on System
# Settings' Battery page) and the stay-awake session service, started with
# the graphical session.
install(FILES data/com.lomiri.system-settings-extras.gschema.xml
    DESTINATION ${CMAKE_INSTALL_DATADIR}/glib-2.0/schemas)
install(PROGRAMS daemon/stay-awake
    DESTINATION ${CMAKE_INSTALL_LIBEXECDIR}/lomiri-system-settings-extras)
install(FILES daemon/lomiri-system-settings-extras-stay-awake.service
    DESTINATION ${CMAKE_INSTALL_PREFIX}/lib/systemd/user)
install(CODE "file(MAKE_DIRECTORY \"\$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/lib/systemd/user/graphical-session.target.wants\")
execute_process(COMMAND ${CMAKE_COMMAND} -E create_symlink ../lomiri-system-settings-extras-stay-awake.service
    \"\$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/lib/systemd/user/graphical-session.target.wants/lomiri-system-settings-extras-stay-awake.service\")")

# The proxy of the network in use (System Settings keeps one per network):
# the proxy session service writes it to GSettings and the session's
# environment; the dispatcher script gives it to Waydroid's Android.
install(PROGRAMS daemon/proxy
    DESTINATION ${CMAKE_INSTALL_LIBEXECDIR}/lomiri-system-settings-extras)
install(FILES daemon/t70proxy.py
    DESTINATION ${CMAKE_INSTALL_LIBEXECDIR}/lomiri-system-settings-extras)
install(FILES daemon/lomiri-system-settings-extras-proxy.service
    DESTINATION ${CMAKE_INSTALL_PREFIX}/lib/systemd/user)
install(CODE "execute_process(COMMAND ${CMAKE_COMMAND} -E create_symlink ../lomiri-system-settings-extras-proxy.service
    \"\$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/lib/systemd/user/graphical-session.target.wants/lomiri-system-settings-extras-proxy.service\")")
install(PROGRAMS daemon/90-t70pro-waydroid-proxy
    DESTINATION ${CMAKE_INSTALL_PREFIX}/lib/NetworkManager/dispatcher.d)

# Translations
file(GLOB po_files po/*.po)
foreach(po ${po_files})
    get_filename_component(lang ${po} NAME_WE)
    set(mo ${CMAKE_CURRENT_BINARY_DIR}/locale/${lang}/${DOMAIN}.mo)
    add_custom_command(OUTPUT ${mo}
        COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_CURRENT_BINARY_DIR}/locale/${lang}
        COMMAND ${MSGFMT} --check -o ${mo} ${po}
        DEPENDS ${po})
    list(APPEND mo_files ${mo})
    install(FILES ${mo} DESTINATION ${CMAKE_INSTALL_LOCALEDIR}/${lang}/LC_MESSAGES)
endforeach()
add_custom_target(translations ALL DEPENDS ${mo_files})
