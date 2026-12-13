XBE_TITLE = Kodi condition comparison
SRCS = $(CURDIR)/check.cpp $(CURDIR)/Event.cpp
NXDK_CXX = y
NXDK_CXXFLAGS += -std=c++17 -O2 -DKODI_COMPARE_NXDK_CONDITIONS -I$(STAGE)/xbmc -I$(STAGE)/xbmc/threads -I$(STAGE)/xbmc/platform/xbox
include $(NXDK_DIR)/Makefile
