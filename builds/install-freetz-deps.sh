#!/bin/bash
# Freetz-NG Build-Dependencies für Debian 13 (trixie)
# Alle Pakete, die auf dem System fehlen
#
# Ausführen als: sudo bash /pfad/zum/script.sh

apt-get update
apt-get install -y \
  autopoint \
  bsdmainutils \
  ccache \
  ecj \
  ftp \
  gettext \
  graphicsmagick \
  imagemagick \
  inkscape \
  intltool \
  java-wrappers \
  lib32ncurses-dev \
  lib32stdc++6 \
  lib32z1-dev \
  libacl1-dev \
  libc6-dev-i386 \
  libcap-dev \
  libelf-dev \
  libglib2.0-dev \
  libgnutls28-dev \
  libncurses5-dev \
  libreadline-dev \
  libsqlite3-dev \
  libssl-dev \
  libstring-crc32-perl \
  libtool-bin \
  libusb-dev \
  libxml2-dev \
  libzstd-dev \
  netcat-traditional \
  patchutils \
  pv \
  sharutils \
  sqlite3 \
  subversion \
  texinfo \
  unar \
  uuid-dev \
  ncftp

echo "✅ Alle Freetz-NG Dependencies installiert."
