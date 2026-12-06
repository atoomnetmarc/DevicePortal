CXX ?= g++
CXXFLAGS ?= -std=c++17 -Wall -Wextra -Werror
CONFIGSTORE_INC ?= ../ConfigStore/src

build/test_device_portal: test/test_device_portal.cpp src/PortalJson.cpp src/PortalConfigCodec.cpp src/PortalJson.h src/PortalConfigCodec.h
	mkdir -p build
	$(CXX) $(CXXFLAGS) -I src -I $(CONFIGSTORE_INC) test/test_device_portal.cpp src/PortalJson.cpp src/PortalConfigCodec.cpp $(CONFIGSTORE_INC)/ConfigStore.cpp -o $@

.PHONY: test clean
test: build/test_device_portal
	./build/test_device_portal

clean:
	rm -rf build
