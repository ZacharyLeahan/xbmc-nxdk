XODK_TITLE := Omega Sunshine lab
XODK_SOURCES := xbox/xodk/tests/sunshine/main.cpp xbox/xodk/application/sunshine/VideoReceiver.cpp xbox/xodk/application/sunshine/HostInfo.cpp
XODK_BUILD_DIR := xbox/build/sunshine/title
XODK_THREAD_STACK_SIZE := 524288
XODK_EXCEPTIONS := yes
XODK_CXXFLAGS_EXTRA := -std=gnu++23 -I$(CURDIR)/xbox/xodk/application -I$(CURDIR)/xbox/port/xbmc/cores -I$(FFMPEG_PREFIX)/include
XODK_LIBRARIES_EXTRA := $(addprefix $(FFMPEG_PREFIX)/lib/lib,avcodec.a avutil.a)
include $(XODK_SDK)/xodk.mk
