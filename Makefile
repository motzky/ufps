.PHONY: config res build run test

config:
	cmake -S . -B ./build -DCMAKE_SYSTEM_NAME=Linux -G "Ninja Multi-Config"

# config-cli:
# 	cmake -S . -B ./build -DCMAKE_SYSTEM_NAME=Linux -G "Ninja Multi-Config" -DUFPS_USE_EMBEDDED_RESOURCE_LOADER=ON

# res:
# ifneq (,$(wildcard ./build/resources))
# 	rm ./build/resources
# endif
# ifneq (,$(wildcard ./assets/resources))
# 	rm ./assets/resources
# endif
# 	cmake --build build --config Release --target resource_packer
# 	./build/tools/resource_packer/Release/resource_packer ./assets ./assets/resources

build:
	cmake --build build --config Debug

run: build
	DRI_PRIME=1 ./build/src/Debug/ufps ./assets

clean:
	cmake --build build --target clean

resources: build
	./build/tools/Debug/resource_packer ./build/ ./assets

# resources:
# 	cmake --build build --config RelWithDebInfo --target resource_packer
# 	./build/tools/RelWithDebInfo/resource_packer ./build/ ./assets

test: build
	cmake --build build --config Debug --target unit_tests
# 	ctest --test-dir ./build -C Debug --progress -j
	./build/tests/Debug/unit_tests --gtest_color=yes

