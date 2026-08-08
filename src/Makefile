CC=g++
OPTS=-g -Werror

TRACES_DIR=../traces
REF_DIR=../correctOutput
REF_PREFETCH_DIR=../correctOutput_with_next_line_prefetcher
RUN_OUT_DIR=run_output

MIPS_OPTS=--icache=128:2:128:2 --dcache=64:4:128:2 --l2cache=128:8:128:50 --memspeed=100
ALPHA_OPTS=--icache=512:2:64:2 --dcache=256:4:64:2 --l2cache=16384:8:64:50 --memspeed=100

all: main.o cache.o
	$(CC) $(OPTS) -O3 -o cache main.o cache.o -lm

main.o: main.cpp cache.hpp
	$(CC) $(OPTS) -O3 -c main.cpp

cache.o: cache.hpp cache.cpp
	$(CC) $(OPTS) -O3 -c cache.cpp

clean:
	rm -f *.o cache;
	rm -rf $(RUN_OUT_DIR)