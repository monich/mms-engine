# -*- Mode: makefile-gmake -*-

.PHONY: all debug release clean cleaner
.PHONY: mms_lib_debug_lib mms_lib_release_lib

#
# Pull in mms-lib configuration
#

MMS_LIB_DIR = ../lib
include $(MMS_LIB_DIR)/Config.mak

#
# Required packages
#

PKGS = gio-unix-2.0 gio-2.0 dconf libgofono libgofonoext libdbusaccess libglibutil libdbuslogserver-gio
LIB_PKGS = $(PKGS) $(GMIME_PKG) $(LIBSOUP_PKG) $(RESOLVER_PKG) $(RESIZE_PKG) libwspcodec

#
# Default target
#

all: debug release

#
# Sources
#

SRC = main.c \
  mms_engine_connection.c \
  mms_engine_connman.c \
  mms_engine_handler.c \
  mms_engine_settings.c \
  mms_engine_transfer.c \
  mms_engine_transfer_list.c \
  mms_engine.c \
  mms_log.c

GEN_SRC = \
  org.nemomobile.MmsEngine.c \
  org.nemomobile.MmsEngine.TransferList.c \
  org.nemomobile.MmsHandler.c

#
# Directories
#

SRC_DIR = .
BUILD_DIR = build
SPEC_DIR = .
GEN_DIR = $(BUILD_DIR)
DEBUG_BUILD_DIR = $(BUILD_DIR)/debug
RELEASE_BUILD_DIR = $(BUILD_DIR)/release

#
# mms-lib
#

MMS_LIB_LIB = libmms.a
MMS_LIB_BUILD_DIR = $(MMS_LIB_DIR)/build
MMS_LIB_DEBUG_LIB = $(MMS_LIB_BUILD_DIR)/debug/$(MMS_LIB_LIB)
MMS_LIB_RELEASE_LIB = $(MMS_LIB_BUILD_DIR)/release/$(MMS_LIB_LIB)

#
# Tools and flags
#

CC = $(CROSS_COMPILE)gcc
LD = $(CC)
WARNINGS += -Wall
INCLUDES += -I. -I$(GEN_DIR) -I$(MMS_LIB_DIR)/include
BASE_FLAGS = -fPIC -g
BASE_LDFLAGS = $(BASE_FLAGS) $(LDFLAGS)
BASE_CFLAGS = $(BASE_FLAGS) $(CFLAGS)
FULL_CFLAGS = $(BASE_CFLAGS) $(DEFINES) $(WARNINGS) $(INCLUDES) -MMD -MP \
  $(shell pkg-config --cflags $(PKGS))
FULL_LDFLAGS = $(BASE_LDFLAGS)
LIBS = $(shell pkg-config --libs $(LIB_PKGS)) -lmagic -ljpeg $(RESIZE_LIBS)

KEEP_SYMBOLS ?= 0

ifdef MMS_ENGINE_VERSION
FULL_CFLAGS += -DMMS_ENGINE_VERSION="$(MMS_ENGINE_VERSION)"
endif

DEBUG_CFLAGS = $(FULL_CFLAGS) -DDEBUG
RELEASE_CFLAGS = $(FULL_CFLAGS) -O2
DEBUG_LDFLAGS = $(LDFLAGS)
RELEASE_LDFLAGS = $(LDFLAGS)

DEBUG_LIBS = $(MMS_LIB_DEBUG_LIB) $(LIBS)
RELEASE_LIBS = $(MMS_LIB_RELEASE_LIB) $(LIBS)

#
# Files
#

DEBUG_OBJS = \
  $(GEN_SRC:%.c=$(DEBUG_BUILD_DIR)/%.o) \
  $(SRC:%.c=$(DEBUG_BUILD_DIR)/%.o)
RELEASE_OBJS = \
  $(GEN_SRC:%.c=$(RELEASE_BUILD_DIR)/%.o) \
  $(SRC:%.c=$(RELEASE_BUILD_DIR)/%.o)
GEN_FILES = $(GEN_SRC:%=$(GEN_DIR)/%)

#
# Dependencies
#

DEPS = $(DEBUG_OBJS:%.o=%.d) $(RELEASE_OBJS:%.o=%.d)
ifneq ($(MAKECMDGOALS),clean)
ifneq ($(strip $(DEPS)),)
-include $(DEPS)
endif
endif

$(GEN_FILES): | $(GEN_DIR)
$(DEBUG_OBJS): | $(DEBUG_BUILD_DIR) $(GEN_SRC:%=$(GEN_DIR)/%)
$(RELEASE_OBJS): | $(RELEASE_BUILD_DIR) $(GEN_SRC:%=$(GEN_DIR)/%)

#
# Rules
#

EXE = mms-engine
DEBUG_EXE = $(DEBUG_BUILD_DIR)/$(EXE)
RELEASE_EXE = $(RELEASE_BUILD_DIR)/$(EXE)

debug: $(DEBUG_EXE)

release: $(RELEASE_EXE)

clean:
	rm -fr $(BUILD_DIR) $(SRC_DIR)/*~

cleaner: clean
	$(MAKE) -C $(MMS_LIB_DIR) clean

$(GEN_DIR) $(DEBUG_BUILD_DIR) $(RELEASE_BUILD_DIR):
	mkdir -p $@

mms_lib_debug_lib mms_lib_release_lib:
	$(MAKE) -C $(MMS_LIB_DIR) $(@:mms_lib_%_lib=%)

$(MMS_LIB_DEBUG_LIB): mms_lib_debug_lib

$(MMS_LIB_RELEASE_LIB): mms_lib_release_lib

$(GEN_DIR)/%.c: $(SPEC_DIR)/%.xml
	gdbus-codegen --generate-c-code $(@:%.c=%) $<

$(DEBUG_BUILD_DIR)/%.o : $(SRC_DIR)/%.c
	$(CC) -c $(DEBUG_CFLAGS) -MT"$@" -MF"$(@:%.o=%.d)" $< -o $@

$(RELEASE_BUILD_DIR)/%.o : $(SRC_DIR)/%.c
	$(CC) -c $(RELEASE_CFLAGS) -MT"$@" -MF"$(@:%.o=%.d)" $< -o $@

$(DEBUG_BUILD_DIR)/%.o : $(GEN_DIR)/%.c
	$(CC) -c $(DEBUG_CFLAGS) -MT"$@" -MF"$(@:%.o=%.d)" $< -o $@

$(RELEASE_BUILD_DIR)/%.o : $(GEN_DIR)/%.c
	$(CC) -c $(RELEASE_CFLAGS) -MT"$@" -MF"$(@:%.o=%.d)" $< -o $@

$(DEBUG_EXE): $(MMS_LIB_DEBUG_LIB) $(DEBUG_OBJS)
	$(LD) $(DEBUG_LDFLAGS) $(DEBUG_OBJS) $(DEBUG_LIBS) -o $@

$(RELEASE_EXE): $(MMS_LIB_RELEASE_LIB) $(RELEASE_OBJS)
	$(LD) $(RELEASE_LDFLAGS) $(RELEASE_OBJS) $(RELEASE_LIBS) -o $@
ifeq ($(KEEP_SYMBOLS),0)
	strip $@
endif
