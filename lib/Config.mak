# -*- Mode: makefile-gmake -*-

GMIME_PKG ?= gmime-3.0

# libsoup

LIBSOUP ?= $(shell echo `if pkg-config --exists libsoup-3.0 ; then echo 3; else echo 2; fi`)

ifeq ($(LIBSOUP),3)
LIBSOUP_PKG ?= libsoup-3.0
RESOLVER_PKG = libcares
MIN_GLIB_VERSION ?= GLIB_VERSION_2_70
else
LIBSOUP_PKG ?= libsoup-2.4
MIN_GLIB_VERSION ?= GLIB_VERSION_2_34
endif

# GLib requirements

DEFINES += -DGLIB_VERSION_MAX_ALLOWED=$(MIN_GLIB_VERSION) \
  -DGLIB_VERSION_MIN_REQUIRED=GLIB_VERSION_MAX_ALLOWED \

#MMS_RESIZE = ImageMagick
MMS_RESIZE = Qt

#
# ImageMagick support
#

ifeq ($(MMS_RESIZE),ImageMagick)
RESIZE_PKG = ImageMagick
RESIZE_DEFINES = -DMMS_RESIZE_IMAGEMAGICK
RESIZE_CFLAGS = $(shell pkg-config --cflags $(RESIZE_PKG))
else
  ifeq ($(MMS_RESIZE),Qt)
    ifeq ($(shell pkg-config --exists Qt5Gui; echo $$?),0)
        RESIZE_PKG = Qt5Gui
    else
        RESIZE_PKG = QtGui
    endif
    RESIZE_LIBS = -lstdc++
    RESIZE_DEFINES = -DMMS_RESIZE_QT
    RESIZE_CPPFLAGS = $(shell pkg-config --cflags $(RESIZE_PKG))
  endif
endif
