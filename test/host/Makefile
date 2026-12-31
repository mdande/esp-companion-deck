# Runs the deck on a desktop machine: make LIBS=<folder with the libraries' checkouts>
# After a firmware build PlatformIO has them in ../../.pio/libdeps/hosyond40.
LIBS ?= ../../.pio/libdeps/hosyond40
SAT = $(LIBS)/companion-microsatellite
FLAGS = -std=gnu++20 -g -O1 -fsanitize=address,undefined -Wall -Wno-maybe-uninitialized -Wno-missing-field-initializers -Wno-unused-function \
	-include ../../include/boards/hosyond_e32r40t.h -DDECK_VERSION=\"0.2.4\" -Imock -I$(SAT)/test/host/mock -I$(SAT)/src -I../../src \
	-isystem $(LIBS)/PNGdec/src -isystem $(LIBS)/ArduinoJson/src -isystem $(LIBS)/TFT_eSPI/Fonts/GFXFF \
	-DARDUINOJSON_ENABLE_ARDUINO_STRING=1 -DARDUINOJSON_ENABLE_ARDUINO_STREAM=0 -DARDUINOJSON_ENABLE_ARDUINO_PRINT=0 -DARDUINOJSON_ENABLE_PROGMEM=0
SOURCES = test_deck.cpp ../../src/display.cpp ../../src/touch.cpp ../../src/update.cpp $(SAT)/src/satellite-protocol.cpp $(SAT)/src/companion-satellite.cpp $(SAT)/src/companion-surface.cpp $(SAT)/src/companion-subscription.cpp
ZLIB = $(addprefix $(LIBS)/PNGdec/src/,adler32.c crc32.c infback.c inffast.c inflate.c inftrees.c zutil.c)

test: build/test_deck build/keys/0.png
	ASAN_OPTIONS=detect_leaks=0 ./build/test_deck
build/keys/0.png: keys.py
	python3 keys.py build/keys
build/test_deck: $(SOURCES) $(wildcard ../../src/* mock/*) ../../include/boards/hosyond_e32r40t.h
	mkdir -p build/z && cd build/z && gcc -c -O1 -D__LINUX__ $(abspath $(ZLIB))
	g++ $(FLAGS) -D__LINUX__ $(SOURCES) $(LIBS)/PNGdec/src/PNGdec.cpp build/z/*.o -o $@
clean:
	rm -rf build
.PHONY: test clean
