if (NOT DEFINED DEVICE_NAME)
  if ( ${GUI} STREQUAL CRGUI_XCB )
    SET(DEVICE_NAME all)
  else ()
    SET(DEVICE_NAME v3)
  endif ( ${GUI} STREQUAL CRGUI_XCB )
  message("Device type is not specified! It's necessary to know device type in order to choose proper keyboard layout, etc...")
  message("Using ${DEVICE_NAME} as default")
  message("Add cmake parameter -D DEVICE_NAME={v3|v5|n516|v3a} to use another device settings")
else ()
  message("Device type is set to ${DEVICE_NAME}")
endif (NOT DEFINED DEVICE_NAME)


#FIND_PACKAGE(Gettext REQUIRED)

#use macros from kwwidgets instead of usual
SET(KWWidgets_CMAKE_DIR ${CMAKE_SOURCE_DIR}/tools/)
INCLUDE(${KWWidgets_CMAKE_DIR}FindGettext.cmake)
INCLUDE(${KWWidgets_CMAKE_DIR}KWWidgetsInternationalizationMacros.cmake)

SET (LANGUAGES bg ca cs de es et fr he hu it lt nl pl pt ro ru tr uk zh)
message( "Languages: ${LANGUAGES}" )

if (DEFINED POCKETBOOK_PRO)
  SET (CR3_SOURCES 
    src/bgfit.cpp
    src/citedlg.cpp 
    src/fsmenu.cpp    
    src/mainwnd.cpp  
    src/recentdlg.cpp 
    src/selnavig.cpp 
    src/tocdlg.cpp 
    src/bmkdlg.cpp   
    src/cr3_def_cover.cpp 
    src/cr3main.cpp  
    src/dictdlg.cpp 
    src/linksdlg.cpp 
    src/numedit.cpp 
    src/scrkbd.cpp   
    src/settings.cpp 
    src/viewdlg.cpp
    src/web.cpp
    src/pb_busy.cpp
    src/ota_update.cpp
    src/pb_kosync.cpp
    src/pb_kosync_api.cpp
    src/pb_toc.cpp
    src/pb_toclist.cpp
    src/pb_quotes.cpp
    src/pb_notes.cpp
    src/pb_returnbar.cpp
    src/pb_popup.cpp
    src/pb_keyboard.cpp
    src/pb_color.cpp
    src/pb_vfpguard.cpp
    src/opds/opdsfeed.cpp
    src/opds/opdsmenu.cpp
    src/opds/opdsbrowser.cpp
    src/opds/opdserror.cpp
  )
  include_directories( ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR}/src/opds )
else ()
  SET (CR3_SOURCES 
    src/bgfit.cpp
    src/citedlg.cpp 
    src/fsmenu.cpp    
    src/mainwnd.cpp  
    src/recentdlg.cpp 
    src/selnavig.cpp 
    src/tocdlg.cpp 
    src/bmkdlg.cpp   
    src/cr3_def_cover.cpp 
    src/cr3main.cpp  
    src/dictdlg.cpp 
    src/linksdlg.cpp 
    src/numedit.cpp 
    src/scrkbd.cpp   
    src/settings.cpp 
    src/viewdlg.cpp
  )
endif (DEFINED POCKETBOOK_PRO)

if (${GUI} STREQUAL CRGUI_PB)
    SET (CR3_STYLES
         data/epub.css  data/fb2.css  data/htm.css  data/rtf.css  data/txt.css data/chm.css data/doc.css data/dict.css
        )
    SET (CR3_SOURCES ${CR3_SOURCES} src/cr3pocketbook.cpp src/pb_dict.cpp src/pb_stardict.cpp src/pb_xdxf.cpp src/pb_stats.cpp src/pb_statsview.cpp src/pb_debug.cpp src/pb_fontpick.cpp src/pb_paper.cpp src/pb_paperpick.cpp src/pb_openwith.cpp src/pb_filemgr.cpp src/pb_fileops.cpp src/pb_filemeta.cpp src/pb_netsrc.cpp src/pb_wifitransfer.cpp src/pb_fileutil.cpp src/pb_fwlibrary.cpp)
    # PDF and DjVu (the picture mode, src/pb_pageview.cpp): -D PDFDJVU_DIR=<folder> names the folder
    # with the sources of MuPDF and DjVuLibre and their static libraries built for the reader
    # (dev/pdfdjvu/fetch_sources.sh, build_libs_arm.sh). Without it the program is built without them.
    if (DEFINED PDFDJVU_DIR AND DEFINED POCKETBOOK_PRO)
        message("PDF and DjVu: libraries of ${PDFDJVU_DIR}")
        ADD_DEFINITIONS(-DCR3_PAGEDOC=1)
        include_directories( ${PDFDJVU_DIR}/mupdf-1.28.6-source/include ${PDFDJVU_DIR}/djvulibre-3.5.29 )
        SET (CR3_SOURCES ${CR3_SOURCES} src/pb_pageview.cpp src/pb_pdfbook.cpp src/pb_bookmaker.cpp src/pb_imageview.cpp)
        SET (CR3_PAGEDOC_SOURCES src/pb_pagedoc.cpp src/pb_pdftext.cpp src/pb_djvutext.cpp)
        SET (CR3_PAGEDOC_LIBS ${PDFDJVU_DIR}/arm/lib/libmupdf.a ${PDFDJVU_DIR}/arm/lib/libmupdf-third.a
                              ${PDFDJVU_DIR}/arm/lib/libdjvulibre.a pthread)
    endif (DEFINED PDFDJVU_DIR AND DEFINED POCKETBOOK_PRO)
    SET (CR3_BIN_DESTINATION system/bin)
else ()
    SET (CR3_STYLES
        data/epub.css  data/fb2.css  data/htm.css  data/rtf.css  data/txt.css data/chm.css
        )
    SET (CR3_BIN_DESTINATION bin)
endif (${GUI} STREQUAL CRGUI_PB)

#   
KWWidgets_CREATE_GETTEXT_TARGETS(
   DOMAIN_NAME "cr3"
   LOCALE_LIST "${LANGUAGES}"
   SOURCES "${CR3_SOURCES}"
   PO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/po
   CREATE_POT_TARGET 1
   CREATE_PO_TARGET 1
   MO_BUILD_DIR ${CMAKE_BINARY_DIR}${CMAKE_DATA_DIR}/i18n
   ADD_MO_TARGET_TO_ALL 1
)
#   CREATE_PO_TARGET
#   CREATE_MO_TARGET

if ( ${GUI} STREQUAL CRGUI_XCB )

    ADD_DEFINITIONS( -DUSE_FONTCONFIG=1 )
    SET(CR3_SOURCES ${CR3_SOURCES} src/cr3xcb.cpp)
    SET (EXTRA_LIBS xcb xcb-aux xcb-atom xcb-image xcb-keysyms xcb-randr fontconfig )

    INSTALL( FILES ${CR3_STYLES} DESTINATION share/cr3)
    INSTALL( FILES data/desktop/cr3.desktop DESTINATION share/applications)
    INSTALL( DIRECTORY data/hyph/ DESTINATION share/cr3/hyph
      FILES_MATCHING PATTERN "*.pdb" )
    INSTALL( DIRECTORY data/hyph/ DESTINATION share/cr3/hyph
      FILES_MATCHING PATTERN "*.pattern" )
    IF (${DEVICE_NAME} STREQUAL all)
        INSTALL( DIRECTORY data/devices/v3/skins DESTINATION share/cr3/v3 )
        INSTALL( DIRECTORY data/devices/n516/skins DESTINATION share/cr3/n516 )
        INSTALL( DIRECTORY data/devices/v3/keymaps/ DESTINATION share/cr3/v3 )
        INSTALL( DIRECTORY data/devices/n516/keymaps/ DESTINATION share/cr3/n516 )
    ELSE()
        INSTALL( DIRECTORY data/devices/${DEVICE_NAME}/skins DESTINATION share/cr3 )
        INSTALL( DIRECTORY data/devices/${DEVICE_NAME}/keymaps DESTINATION share/cr3 )
    ENDIF(${DEVICE_NAME} STREQUAL all)
    INSTALL( DIRECTORY data/manual/ DESTINATION share/cr3/manual )
    INSTALL( DIRECTORY ${CMAKE_BINARY_DIR}${CMAKE_DATA_DIR}/i18n/ DESTINATION share/locale
      FILES_MATCHING PATTERN "*.mo" )

elseif ( ${GUI} STREQUAL CRGUI_QT )

    FIND_PACKAGE( Qt4 REQUIRED )
    INCLUDE(${QT_USE_FILE})
    
    SET(CR3_SOURCES ${CR3_SOURCES} src/cr3qt.cpp)
    SET (EXTRA_LIBS ${QT_LIBRARIES} ${STD_LIBS} )

    INSTALL( FILES ${CR3_STYLES} DESTINATION root/crengine)
    INSTALL( DIRECTORY data/hyph/ DESTINATION root/crengine/hyph
      FILES_MATCHING PATTERN "*.pdb" )
    INSTALL( DIRECTORY data/hyph/ DESTINATION root/crengine/hyph
      FILES_MATCHING PATTERN "*.pattern" )
    INSTALL( DIRECTORY data/devices/${DEVICE_NAME}/skins/default/ DESTINATION root/crengine/skin )
    INSTALL( DIRECTORY data/devices/${DEVICE_NAME}/keymaps/ DESTINATION root/crengine )
    INSTALL( DIRECTORY data/manual/ DESTINATION root/crengine/manual )

    FOREACH(LANGUAGE ${LANGUAGES})
        SET(MO_FILE "${CMAKE_BINARY_DIR}/i18n/${LANGUAGE}/LC_MESSAGES/cr3.mo")
        INSTALL(FILES ${MO_FILE} DESTINATION root/crengine/i18n RENAME ${LANGUAGE}.mo)
    ENDFOREACH(LANGUAGE ${LANGUAGES})

elseif ( ${GUI} STREQUAL CRGUI_NANOX )

    SET(CR3_SOURCES ${CR3_SOURCES} src/cr3nanox.cpp)
    SET (EXTRA_LIBS nano-X pthread ${DBUS_LIBRARIES} )
    if (ENABLE_DBUS_VIEWER_EVENTS)
        SET (EXTRA_LIBS ${EXTRA_LIBS} ${DBUS_LIBRARIES} )
    endif(ENABLE_DBUS_VIEWER_EVENTS)

    INSTALL( FILES ${CR3_STYLES} DESTINATION root/crengine)
    INSTALL( DIRECTORY data/hyph/ DESTINATION root/crengine/hyph
      FILES_MATCHING PATTERN "*.pdb" )
    INSTALL( DIRECTORY data/hyph/ DESTINATION root/crengine/hyph
      FILES_MATCHING PATTERN "*.pattern" )
    INSTALL( DIRECTORY data/devices/${DEVICE_NAME}/skins/default/ DESTINATION root/crengine/skin )
    INSTALL( DIRECTORY data/devices/${DEVICE_NAME}/keymaps/ DESTINATION root/crengine )
    INSTALL( DIRECTORY data/manual/ DESTINATION root/crengine/manual )

    FOREACH(LANGUAGE ${LANGUAGES})
        SET(MO_FILE "${CMAKE_BINARY_DIR}/i18n/${LANGUAGE}/LC_MESSAGES/cr3.mo")
        INSTALL(FILES ${MO_FILE} DESTINATION root/crengine/i18n RENAME ${LANGUAGE}.mo)
    ENDFOREACH(LANGUAGE ${LANGUAGES})

#    INSTALL( DIRECTORY ${CMAKE_BINARY_DIR}/cr3gui/po/ DESTINATION root/crengine/i18n
#      FILES_MATCHING PATTERN "*.mo" )
    SET (CR3_BIN_DESTINATION root)

elseif ( ${GUI} STREQUAL CRGUI_JINKE_PLUGIN )

    SET(CR3_SOURCES ${CR3_SOURCES} src/cr3jinke.cpp)

    INSTALL( FILES ${CR3_STYLES} DESTINATION root/crengine)
    INSTALL( DIRECTORY data/hyph/ DESTINATION root/crengine/hyph
      FILES_MATCHING PATTERN "*.pdb" )
    INSTALL( DIRECTORY data/hyph/ DESTINATION root/crengine/hyph
      FILES_MATCHING PATTERN "*.pattern" )
    INSTALL( DIRECTORY data/devices/${DEVICE_NAME}/skins/default/ DESTINATION root/crengine/skin )
    INSTALL( DIRECTORY data/devices/${DEVICE_NAME}/keymaps/ DESTINATION root/crengine )
    INSTALL( DIRECTORY data/manual/ DESTINATION root/crengine/manual )

    FOREACH(LANGUAGE ${LANGUAGES})
        SET(MO_FILE "${CMAKE_BINARY_DIR}/i18n/${LANGUAGE}/LC_MESSAGES/cr3.mo")
        INSTALL(FILES ${MO_FILE} DESTINATION root/crengine/i18n RENAME ${LANGUAGE}.mo)
#        INSTALL(FILES ${MO_FILE} DESTINATION root/crengine/i18n RENAME cr3_${LANGUAGE}.mo)
    ENDFOREACH(LANGUAGE ${LANGUAGES})

#    INSTALL( DIRECTORY ${CMAKE_BINARY_DIR}/cr3gui/po/ DESTINATION root/crengine/i18n
#      FILES_MATCHING PATTERN "*.mo" )
    SET (CR3_BIN_DESTINATION usr/lib)

elseif ( ${GUI} STREQUAL CRGUI_WIN32 )

    SET(CR3_SOURCES ${CR3_SOURCES} src/cr3win.cpp)

    INSTALL( FILES ${CR3_STYLES} DESTINATION crengine)
    INSTALL( DIRECTORY data/hyph/ DESTINATION crengine/hyph
      FILES_MATCHING PATTERN "*.pdb" )
    INSTALL( DIRECTORY data/hyph/ DESTINATION crengine/hyph
      FILES_MATCHING PATTERN "*.pattern" )
    INSTALL( DIRECTORY data/devices/${DEVICE_NAME}/skins/default/ DESTINATION crengine/skin )
    INSTALL( DIRECTORY data/devices/${DEVICE_NAME}/keymaps/ DESTINATION crengine )
    INSTALL( DIRECTORY data/manual/ DESTINATION crengine/manual )
    INSTALL( DIRECTORY ${CMAKE_BINARY_DIR}/cr3gui/po/ DESTINATION cr3/i18n
      FILES_MATCHING PATTERN "*.mo" )
    SET (CR3_BIN_DESTINATION .)

elseif (${GUI} STREQUAL CRGUI_PB)
#    SET(CR3_SOURCES ${CR3_SOURCES} src/cr3pocketbook.cpp)
    # ADD_DEFINITIONS(-Wno-format-y2k)
    # ADD_DEFINITIONS(-fomit-frame-pointer)
    # ADD_DEFINITIONS(-fsigned-char)
    # ADD_DEFINITIONS(-s)
    if (POCKETBOOK_PRO)

      Message("Will build for pocketbook PRO")
      ADD_DEFINITIONS(-DPOCKETBOOK_PRO=1)

      if (POCKETBOOK_PRO_PRO2)
        Message("Will build for firmware 2")
        ADD_DEFINITIONS(-DPOCKETBOOK_PRO_PRO2=1)
      else (POCKETBOOK_PRO_PRO2) 

        if (POCKETBOOK_PRO_FW5)
          Message("Will build for firmware 5")
          ADD_DEFINITIONS(-DPOCKETBOOK_PRO_FW5=1)
        else (POCKETBOOK_PRO_FW5) 
          Message("Will build for firmware 4")
        endif (POCKETBOOK_PRO_FW5) 

      endif (POCKETBOOK_PRO_PRO2) 

    endif (POCKETBOOK_PRO) 

    if (BACKGROUND_CACHE_FILE_CREATION)
      ADD_DEFINITIONS(-DBACKGROUND_CACHE_FILE_CREATION=1)
    endif (BACKGROUND_CACHE_FILE_CREATION) 
    FIND_LIBRARY(INKVIEW_LIB inkview)
    IF (ENABLE_PB_DB_STATE)
    FIND_LIBRARY (BOOKSTATE_LIB bookstate)
    IF (BOOKSTATE_LIB)
        ADD_DEFINITIONS( -DPB_DB_STATE_SUPPORTED=1 )
        message("bookstate library found!")
        SET (BOOKSTATE_LIB dl )
    ELSE (BOOKSTATE_LIB)
        message("bookstate library not found!")
        SET (BOOKSTATE_LIB "")
    ENDIF (BOOKSTATE_LIB)
    ENDIF (ENABLE_PB_DB_STATE)
    IF (INKVIEW_LIB)
	IF (DEFINED POCKETBOOK_EMU_GTK)
	    FIND_PACKAGE (GTK2 REQUIRED)
	    FIND_PACKAGE (CURL REQUIRED)
	ENDIF (DEFINED POCKETBOOK_EMU_GTK)
        SET (EXTRA_LIBS ${INKVIEW_LIB} ${BOOKSTATE_LIB} ${GTK2_LIBRARIES} ${CURL_LIBRARIES})
    ELSE (INKVIEW_LIB)
	  message("libinkview library not found!")
    ENDIF (INKVIEW_LIB)

    FIND_PROGRAM(ZIP_EXECUTABLE zip)
    IF(NOT ZIP_EXECUTABLE)
	MESSAGE(FATAL_ERROR "Unable to find 'zip' executable")
    ENDIF(NOT ZIP_EXECUTABLE)

    SET( cr3_skin_default ${CMAKE_CURRENT_BINARY_DIR}/default.cr3skin )
    ADD_CUSTOM_COMMAND(OUTPUT ${cr3_skin_default} COMMAND ${ZIP_EXECUTABLE} -j ${cr3_skin_default} ${CMAKE_CURRENT_SOURCE_DIR}/data/devices/${DEVICE_NAME}/skins/default/* )
    ADD_CUSTOM_TARGET( skin_default ALL DEPENDS ${cr3_skin_default} )
    
    SET( cr3_skin_pb62x ${CMAKE_CURRENT_BINARY_DIR}/pb62x.cr3skin )
    ADD_CUSTOM_COMMAND(OUTPUT ${cr3_skin_pb62x} COMMAND ${ZIP_EXECUTABLE} -j ${cr3_skin_pb62x} ${CMAKE_CURRENT_SOURCE_DIR}/data/devices/${DEVICE_NAME}/skins/pb62x/* )
    ADD_CUSTOM_TARGET( skin_pb62x ALL DEPENDS ${cr3_skin_pb62x} )

    SET( cr3_skin_pb626fw5 ${CMAKE_CURRENT_BINARY_DIR}/pb626fw5.cr3skin )
    ADD_CUSTOM_COMMAND(OUTPUT ${cr3_skin_pb626fw5} COMMAND ${ZIP_EXECUTABLE} -j ${cr3_skin_pb626fw5} ${CMAKE_CURRENT_SOURCE_DIR}/data/devices/${DEVICE_NAME}/skins/pb626fw5/* )
    ADD_CUSTOM_TARGET( skin_pb626fw5 ALL DEPENDS ${cr3_skin_pb626fw5} )

    SET( cr3_skin_pb631fw5 ${CMAKE_CURRENT_BINARY_DIR}/pb631fw5.cr3skin )
    ADD_CUSTOM_COMMAND(OUTPUT ${cr3_skin_pb631fw5} COMMAND ${ZIP_EXECUTABLE} -j ${cr3_skin_pb631fw5} ${CMAKE_CURRENT_SOURCE_DIR}/data/devices/${DEVICE_NAME}/skins/pb631fw5/* )
    ADD_CUSTOM_TARGET( skin_pb631fw5 ALL DEPENDS ${cr3_skin_pb631fw5} )

    SET( cr3_skin_pb740fw5 ${CMAKE_CURRENT_BINARY_DIR}/pb740fw5.cr3skin )
    ADD_CUSTOM_COMMAND(OUTPUT ${cr3_skin_pb740fw5} COMMAND ${ZIP_EXECUTABLE} -j ${cr3_skin_pb740fw5} ${CMAKE_CURRENT_SOURCE_DIR}/data/devices/${DEVICE_NAME}/skins/pb740fw5/* )
    ADD_CUSTOM_TARGET( skin_pb740fw5 ALL DEPENDS ${cr3_skin_pb740fw5} )

    SET( cr3_skin_pb618fw5 ${CMAKE_CURRENT_BINARY_DIR}/pb618fw5.cr3skin )
    ADD_CUSTOM_COMMAND(OUTPUT ${cr3_skin_pb618fw5} COMMAND ${ZIP_EXECUTABLE} -j ${cr3_skin_pb618fw5} ${CMAKE_CURRENT_SOURCE_DIR}/data/devices/${DEVICE_NAME}/skins/pb618fw5/* )
    ADD_CUSTOM_TARGET( skin_pb618fw5 ALL DEPENDS ${cr3_skin_pb618fw5} )

    SET( cr3_skin_pb700fw5 ${CMAKE_CURRENT_BINARY_DIR}/pb700fw5.cr3skin )
    ADD_CUSTOM_COMMAND(OUTPUT ${cr3_skin_pb700fw5} COMMAND ${ZIP_EXECUTABLE} -j ${cr3_skin_pb700fw5} ${CMAKE_CURRENT_SOURCE_DIR}/data/devices/${DEVICE_NAME}/skins/pb700fw5/* )
    ADD_CUSTOM_TARGET( skin_pb700fw5 ALL DEPENDS ${cr3_skin_pb700fw5} )

    SET( cr3_skin_pbXfw5 ${CMAKE_CURRENT_BINARY_DIR}/pbXfw5.cr3skin )
    ADD_CUSTOM_COMMAND(OUTPUT ${cr3_skin_pbXfw5} COMMAND ${ZIP_EXECUTABLE} -j ${cr3_skin_pbXfw5} ${CMAKE_CURRENT_SOURCE_DIR}/data/devices/${DEVICE_NAME}/skins/pbXfw5/* )
    ADD_CUSTOM_TARGET( skin_pbXfw5 ALL DEPENDS ${cr3_skin_pbXfw5} )

    INSTALL( FILES ${CR3_STYLES} DESTINATION system/share/cr3)
    INSTALL( DIRECTORY data/hyph/ DESTINATION system/share/cr3/hyph
      FILES_MATCHING PATTERN "*.pdb" )
    INSTALL( DIRECTORY data/hyph/ DESTINATION system/share/cr3/hyph
      FILES_MATCHING PATTERN "*.pattern" )
    INSTALL( DIRECTORY data/chn/ DESTINATION system/share/cr3/chn
      FILES_MATCHING PATTERN "*.dic" )
#    INSTALL( DIRECTORY data/devices/${DEVICE_NAME}/skins/default/ DESTINATION system/share/cr3/skin )
    INSTALL( FILES ${cr3_skin_default} DESTINATION system/share/cr3/skins )
    INSTALL( FILES ${cr3_skin_pb62x} DESTINATION system/share/cr3/skins )
    INSTALL( FILES ${cr3_skin_pb626fw5} DESTINATION system/share/cr3/skins )
    INSTALL( FILES ${cr3_skin_pb631fw5} DESTINATION system/share/cr3/skins )
    INSTALL( FILES ${cr3_skin_pb740fw5} DESTINATION system/share/cr3/skins )
    INSTALL( FILES ${cr3_skin_pb618fw5} DESTINATION system/share/cr3/skins )
    INSTALL( FILES ${cr3_skin_pb700fw5} DESTINATION system/share/cr3/skins )
    INSTALL( FILES ${cr3_skin_pbXfw5} DESTINATION system/share/cr3/skins )
    INSTALL( DIRECTORY data/devices/${DEVICE_NAME}/keymaps/ DESTINATION system/share/cr3/keymaps )
    INSTALL( DIRECTORY data/manual/ DESTINATION system/share/cr3/manual )

    FOREACH(LANGUAGE ${LANGUAGES})
        SET(MO_FILE "${CMAKE_BINARY_DIR}/i18n/${LANGUAGE}/LC_MESSAGES/cr3.mo")
        INSTALL(FILES ${MO_FILE} DESTINATION system/share/cr3/i18n RENAME ${LANGUAGE}.mo)
    ENDFOREACH(LANGUAGE ${LANGUAGES})

endif ( ${GUI} STREQUAL CRGUI_XCB )


if ( ${GUI} STREQUAL CRGUI_JINKE_PLUGIN )
    ADD_LIBRARY(fb2 SHARED ${CR3_SOURCES})
    TARGET_LINK_LIBRARIES(fb2 crengine tinydict ${EXTRA_LIBS} ${STD_LIBS})
    if (DEFINED CMAKE_STRIP)
       MESSAGE("Strip command: ${CMAKE_STRIP} ${CMAKE_BINARY_DIR}/cr3gui/libfb2.so" )
       EXECUTE_PROCESS( COMMAND ${CMAKE_STRIP} ${CMAKE_BINARY_DIR}/cr3gui/libfb2.so )
    endif (DEFINED CMAKE_STRIP)
    INSTALL( TARGETS fb2 LIBRARY DESTINATION ${CR3_BIN_DESTINATION} )
elseif (${GUI} STREQUAL CRGUI_PB)
    # JSON reader of the program update (src/ota_core.h): thirdparty/cjson, compiled into the
    # program. It is not in CR3_SOURCES: those are the files with strings to translate.
    SET (CR3_EXTRA_SOURCES)
    if (DEFINED POCKETBOOK_PRO)
        # the item of the Applications screen in the list of the firmware (src/pb_appitem.h), JSON too
        SET (CR3_EXTRA_SOURCES ${CMAKE_SOURCE_DIR}/thirdparty/cjson/cJSON.c src/pb_appitem.cpp)
        include_directories( ${CMAKE_SOURCE_DIR}/thirdparty/cjson )
        # The books sent over Wi-Fi (src/pb_wifitransfer.h): the web server CivetWeb, without
        # HTTPS, CGI and the files of a folder served by themselves; the QR code of its address
        # (qrcodegen). Both are C99.
        SET (CR3_CIVETWEB ${CMAKE_SOURCE_DIR}/thirdparty/civetweb/src/civetweb.c)
        SET (CR3_QRCODEGEN ${CMAKE_SOURCE_DIR}/thirdparty/qrcodegen/qrcodegen.c)
        set_source_files_properties( ${CR3_CIVETWEB} PROPERTIES COMPILE_FLAGS
                                     "-std=gnu99 -DNO_SSL -DNO_CGI -DNO_FILES -DNO_CACHING -DNO_SSL_DL -w" )
        set_source_files_properties( ${CR3_QRCODEGEN} PROPERTIES COMPILE_FLAGS "-std=gnu99" )
        SET (CR3_EXTRA_SOURCES ${CR3_EXTRA_SOURCES} ${CR3_CIVETWEB} ${CR3_QRCODEGEN})
        include_directories( ${CMAKE_SOURCE_DIR}/thirdparty/civetweb/include ${CMAKE_SOURCE_DIR}/thirdparty/qrcodegen )
        # SMB of the network folders of the file manager (src/pb_netsrc.h): libsmb2 compiled into
        # a library of the program with the configuration kept in thirdparty/libsmb2-config (its
        # own CMake installs a library and headers, which do not belong in the package); no
        # Kerberos, no DCE/RPC
        SET (CR3_SMB2_DIR ${CMAKE_SOURCE_DIR}/thirdparty/libsmb2)
        SET (CR3_SMB2_NAMES aes aes_reference aes128ccm aes_apple alloc asn1-ber compat errors hmac hmac-md5 init
             libsmb2 md4c md5 ntlmssp pdu quic smbdirect sha1 sha224-256 sha384-512 smb2-cmd-cancel
             smb2-cmd-close smb2-cmd-create smb2-cmd-echo smb2-cmd-error smb2-cmd-flush smb2-cmd-ioctl
             smb2-cmd-lock smb2-cmd-logoff smb2-cmd-negotiate smb2-cmd-notify-change smb2-cmd-oplock-break
             smb2-cmd-query-directory smb2-cmd-query-info smb2-cmd-read smb2-cmd-session-setup
             smb2-cmd-set-info smb2-cmd-tree-connect smb2-cmd-tree-disconnect smb2-cmd-write
             smb2-data-file-info smb2-data-filesystem-info smb2-data-security-descriptor
             smb2-data-reparse-point smb2-share-enum smb3-seal smb2-signing socket spnego-wrapper sync
             timestamps unicode usha)
        SET (CR3_SMB2_SOURCES)
        foreach (name ${CR3_SMB2_NAMES})
            list (APPEND CR3_SMB2_SOURCES ${CR3_SMB2_DIR}/lib/${name}.c)
        endforeach (name)
        ADD_LIBRARY(cr3smb2 STATIC ${CR3_SMB2_SOURCES})
        set_target_properties(cr3smb2 PROPERTIES COMPILE_FLAGS "-w")
        target_compile_definitions(cr3smb2 PRIVATE HAVE_CONFIG_H HAVE_DEV_URANDOM _FILE_OFFSET_BITS=64
                                   "_U_=__attribute__((unused))")
        target_include_directories(cr3smb2 BEFORE PRIVATE ${CMAKE_SOURCE_DIR}/thirdparty/libsmb2-config
                                   ${CR3_SMB2_DIR}/include ${CR3_SMB2_DIR}/include/smb2 ${CR3_SMB2_DIR}/lib)
        include_directories( ${CR3_SMB2_DIR}/include )
        # librt: clock_gettime of CivetWeb (the glibc of the firmware keeps it there)
        SET (CR3_NET_LIBS cr3smb2 pthread rt)
    endif (DEFINED POCKETBOOK_PRO)
    ADD_EXECUTABLE(cr3-pb.app ${CR3_SOURCES} ${CR3_EXTRA_SOURCES} ${CR3_PAGEDOC_SOURCES})
    # the libraries of PDF and DjVu stand before FreeType, zlib and libjpeg of STD_LIBS, which they use
    TARGET_LINK_LIBRARIES(cr3-pb.app crengine tinydict ${EXTRA_LIBS} ${CR3_PAGEDOC_LIBS} ${CR3_NET_LIBS} ${STD_LIBS})
    if (DEFINED CR3_PAGEDOC_LIBS)
        # MuPDF and DjVuLibre are compiled with a section for every function: what the program
        # does not call (writing and editing of PDF files, the other output formats) is left out
        set_target_properties(cr3-pb.app PROPERTIES LINK_FLAGS "-Wl,--gc-sections")
    endif (DEFINED CR3_PAGEDOC_LIBS)
    if (DEFINED CMAKE_STRIP)
       MESSAGE("Strip command:  ${CMAKE_STRIP} ${CMAKE_BINARY_DIR}/cr3gui/cr3-pb.app" )
       EXECUTE_PROCESS( COMMAND ${CMAKE_STRIP} ${CMAKE_BINARY_DIR}/cr3gui/cr3-pb.app )
    endif (DEFINED CMAKE_STRIP)
    INSTALL( TARGETS cr3-pb.app RUNTIME DESTINATION ${CR3_BIN_DESTINATION} )
else()
    ADD_EXECUTABLE(cr3 ${CR3_SOURCES})
    TARGET_LINK_LIBRARIES(cr3 crengine tinydict ${EXTRA_LIBS} ${STD_LIBS})
    if (DEFINED CMAKE_STRIP)
       MESSAGE("Strip command:  ${CMAKE_STRIP} ${CMAKE_BINARY_DIR}/cr3gui/cr3" )
       EXECUTE_PROCESS( COMMAND ${CMAKE_STRIP} ${CMAKE_BINARY_DIR}/cr3gui/cr3 )
    endif (DEFINED CMAKE_STRIP)
    INSTALL( TARGETS cr3 RUNTIME DESTINATION ${CR3_BIN_DESTINATION} )
endif ( ${GUI} STREQUAL CRGUI_JINKE_PLUGIN )

if (${GUI} STREQUAL CRGUI_XCB)
    SET(LOGOCNV_SOURCES src/logoconv.cpp)
    ADD_EXECUTABLE(logocnv ${LOGOCNV_SOURCES})
    TARGET_LINK_LIBRARIES(logocnv crengine ${STD_LIBS} ${EXTRA_LIBS})
endif (${GUI} STREQUAL CRGUI_XCB)


