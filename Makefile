CC ?= clang
CFLAGS = -O3 -std=c11 -Wall -Wextra -Isrc -lm

all: test_suite embodied_server bench_1m

test_suite: src/world.c src/world.h src/test_suite.c
	$(CC) $(CFLAGS) src/world.c src/test_suite.c -o test_suite

embodied_server: src/world.c src/world.h src/frame_pack.h src/c_server.c
	$(CC) $(CFLAGS) src/world.c src/c_server.c -o embodied_server

wasm: src/world.c src/world.h src/frame_pack.h src/wasm_bridge.c web/c_viewer.html
	mkdir -p dist_wasm
	emcc -O3 -std=c11 -msimd128 -Isrc src/wasm_bridge.c src/world.c -lm \
		-sMODULARIZE=1 -sEXPORT_NAME=createEmbodiedModule \
		-sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=67108864 \
		-sEXPORTED_FUNCTIONS='["_wasm_init","_wasm_seed","_wasm_step_frame","_wasm_frame_ptr","_wasm_config","_wasm_shock","_wasm_action","_wasm_save_file","_wasm_load_file"]' \
		-sEXPORTED_RUNTIME_METHODS='["ccall","HEAPU8","FS"]' \
		-o dist_wasm/embodied.js
	python3 -c 's=open("web/c_viewer.html").read(); i=s.rfind("<script>"); open("dist_wasm/index.html","w").write(s[:i]+"<script>window.EMBODIED_WASM=true;</script>\n<script src=\"./embodied.js\"></script>\n<script>"+s[i+8:])'

bench_1m: src/world.c src/world.h src/bench_1m.c
	$(CC) $(CFLAGS) src/world.c src/bench_1m.c -o bench_1m

serve: embodied_server
	./run_c_viewer.sh

test: test_suite
	./test_suite

clean:
	rm -f test_suite embodied_server bench_1m
