
CoolReader 3 for PocketBook, with an OPDS catalog browser, a file manager, network
folders and books sent over Wi-Fi.

Source code, releases and the install:
  https://github.com/pozhydaiev7/pocketbook-coolreader-opds

It is a fork of:
  https://github.com/blchinezu/pocketbook-coolreader
  https://sourceforge.net/p/crengine/crengine/ci/pocketbook-port/tree/


Package structure:

  /README
    This file

  /install.sh
    Used by CR3 for automatic updates (OTA Update)
    It's called by CR3 if it finds a "latest.zip" package in the device.

  /package.version
    Keeps package info: version, date, build, branch

  /applications/CoolReader.app
    The item "CoolReader" of the Applications screen. Must be copied to device. Start
    it once after the install: at its first start CR3 puts itself first in the file
    associations of the device (system/config/extensions.cfg), so that books open in
    it by a tap. The package brings no file associations.

  /applications/icons/coolreader.bmp, coolreader_f.bmp
    The icon of that item; CR3 names it to the firmware (system/config/desktop/view.json).

  /system/config/cr3/
    It's the folder that keeps the CR3 configuration.
    It's automatically created so there's no need to copy it to device.

  /system/bin/
    Must be copied to device (contains the launcher)

  /system/share/
    Must be copied to device (contains all the CR3 required files)


Package type:

  pro5 - for devices with firmware 5 and 6; the only one built
