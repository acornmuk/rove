APP := io.local.Rove
PREFIX ?= $(HOME)/.local
PACKAGES := gtk4 gio-unix-2.0 libudev
LIBAV_PACKAGES := libavformat libavcodec libavutil
# 채널 정보에 FFmpeg 5.1의 AVChannelLayout을 쓴다. make LIBAV= 로 동영상 정보를 제외한다.
LIBAV := $(shell pkg-config --exists $(LIBAV_PACKAGES) 'libavutil >= 57.28.100' && echo 1)
ifneq ($(LIBAV),)
PACKAGES += $(LIBAV_PACKAGES)
CPPFLAGS += -DROVE_HAVE_LIBAV=1
endif
CPPFLAGS += -Isrc -DROVE_APP_ID='"$(APP)"' $(shell pkg-config --cflags $(PACKAGES))
CXXFLAGS += -std=c++20 -O2 -Wall -Wextra -pthread
LDLIBS += $(shell pkg-config --libs $(PACKAGES)) -pthread

SOURCES := $(wildcard src/files/*.cpp src/storage/*.cpp src/ui/*.cpp)
COMMON := $(SOURCES:src/%.cpp=build/%.o)

rove: build/main.o $(COMMON)
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@

benchmark: build/benchmark.o $(COMMON)
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@

build/benchmark.o: benchmark.cpp Makefile
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@

build/%.o: src/%.cpp Makefile
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@

-include $(COMMON:.o=.d) build/main.d build/benchmark.d

.PHONY: install set-default
install: rove
	install -Dm755 rove "$(PREFIX)/bin/rove"
	install -Dm644 rove.svg "$(PREFIX)/share/icons/hicolor/scalable/apps/$(APP).svg"
	install -d "$(PREFIX)/share/applications"
	sed 's|@BIN@|$(PREFIX)/bin/rove|;s|@APP@|$(APP)|' rove.desktop.in > "$(PREFIX)/share/applications/$(APP).desktop"
	desktop-file-validate "$(PREFIX)/share/applications/$(APP).desktop"
	install -d "$(PREFIX)/share/dbus-1/services"
	sed 's|@BIN@|$(PREFIX)/bin/rove|' org.freedesktop.FileManager1.service.in > "$(PREFIX)/share/dbus-1/services/org.freedesktop.FileManager1.service"

set-default: install
	xdg-mime default $(APP).desktop inode/directory
