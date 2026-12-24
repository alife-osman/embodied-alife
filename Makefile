CC ?= clang
CFLAGS = -O3 -std=c11 -Wall -Wextra -Isrc -lm

all: test_suite embodied_server bench_1m

test_suite: src/world.c src/world.h src/test_suite.c
	$(CC) $(CFLAGS) src/world.c src/test_suite.c -o test_suite

embodied_server: src/world.c src/world.h src/c_server.c
	$(CC) $(CFLAGS) src/world.c src/c_server.c -o embodied_server

bench_1m: src/world.c src/world.h src/bench_1m.c
	$(CC) $(CFLAGS) src/world.c src/bench_1m.c -o bench_1m

serve: embodied_server
	./run_c_viewer.sh

test: test_suite
	./test_suite

clean:
	rm -f test_suite embodied_server bench_1m
