CXX ?= c++
CXXFLAGS = -std=c++17 -Wall -Wextra -Werror -pedantic -Iinclude
CORE = src/thermostat/ThermostatController.cpp src/storage/FileSettings.cpp
.PHONY: all test clean
all: build/simulator
build:
	mkdir -p build
build/simulator: src/main.cpp $(CORE) $(wildcard include/*.h) | build
	$(CXX) $(CXXFLAGS) src/main.cpp $(CORE) -o $@
build/tests: test/test_main.cpp $(CORE) $(wildcard include/*.h) | build
	$(CXX) $(CXXFLAGS) test/test_main.cpp $(CORE) -o $@
test: build/tests build/wifi-tests build/two-button-tests
	./build/tests
	./build/wifi-tests
	./build/two-button-tests
clean:
	rm -rf build

build/screen-bridge: simulator/bridge.cpp $(CORE) $(wildcard include/*.h) | build
	$(CXX) $(CXXFLAGS) simulator/bridge.cpp $(CORE) -o $@
.PHONY: screen
screen:
	python3 simulator/server.py

.PHONY: lvgl
lvgl:
	cmake -S . -B build/lvgl
	cmake --build build/lvgl -j4
	./build/lvgl/thermostat-lvgl

build/wifi-tests: test/test_wifi.cpp src/network/WifiSetup.cpp include/WifiSetup.h simulator/lvgl/SimulatedWifi.h | build
	$(CXX) $(CXXFLAGS) -Isimulator/lvgl test/test_wifi.cpp src/network/WifiSetup.cpp -o $@

build/two-button-tests: test/test_two_buttons.cpp include/TwoButtonInput.h | build
	$(CXX) $(CXXFLAGS) test/test_two_buttons.cpp -o $@
