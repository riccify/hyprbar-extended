CXXFLAGS ?= -O2
TITLEBARS_HEADERS ?= .deps
HEADER = $(TITLEBARS_HEADERS)/globals.hpp
PKGS = hyprland pixman-1 libdrm libinput libudev wayland-server xkbcommon openssl

hyprbar-extended.so: main.cpp $(HEADER) $(TITLEBARS_HEADERS)/barDeco.hpp Makefile styles.hpp
	echo "78ed48b5d9324d7d7db1bb5faa77d1ea7a8355c8d2e85f51a6b936b7cb8693c5  $(HEADER)" | sha256sum -c -
	echo "65bc77513524ce52d90928d4cdfecf94126ed81a78569324d0b1551b319fb3b1  $(TITLEBARS_HEADERS)/barDeco.hpp" | sha256sum -c -
	$(CXX) $(CXXFLAGS) -std=c++23 -shared -fPIC -fno-access-control -fno-gnu-unique -I$(TITLEBARS_HEADERS) $$(pkg-config --cflags $(PKGS)) $< -o $@ -lcrypto -ldl

.deps/%.hpp:
	mkdir -p .deps
	curl -fsSL https://raw.githubusercontent.com/omacom/omarchy-hyprland-titlebars/7e901cb8f3e9b5c04fac26ffc36a93f209307521/$*.hpp -o $@.tmp
	mv $@.tmp $@
