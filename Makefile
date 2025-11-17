CC = gcc
CFLAGS = -g -Wvla -Wall -Wextra -Wpedantic -Wconversion -Werror -D_GNU_SOURCE
OFLAGS = -lm
COMMON_DEPS = src/headers/*.h
RUN = ./bin/master config/$(file)

all: folders build/common.o bin/master bin/atom bin/supply bin/activator bin/inhibitor bin/dummy

folders:
	mkdir -p build
	mkdir -p bin

build/%.o: src/c/%.c $(COMMON_DEPS)
	$(CC) $(CFLAGS) -c $< -o $@

bin/master: build/master.o $(COMMON_DEPS)
	$(CC) -o bin/master build/common.o build/master.o $(OFLAGS)

bin/atom: build/atom.o $(COMMON_DEPS)
	$(CC) -o bin/atom build/common.o build/atom.o $(OFLAGS)

bin/supply: build/supply.o $(COMMON_DEPS)
	$(CC) -o bin/supply build/common.o build/supply.o $(OFLAGS)

bin/activator: build/activator.o $(COMMON_DEPS)
	$(CC) -o bin/activator build/common.o build/activator.o $(OFLAGS)

bin/inhibitor: build/inhibitor.o $(COMMON_DEPS)
	$(CC) -o bin/inhibitor build/common.o build/inhibitor.o $(OFLAGS)

bin/dummy: build/dummy.o $(COMMON_DEPS)
	$(CC) -o bin/dummy build/common.o build/dummy.o $(OFLAGS)

clean:
	$(RM) build/*
	$(RM) bin/*

run: 
	$(RUN)

timeout:
	./bin/master config/1_timeout.txt

explode:
	./bin/master config/2_explode.txt

blackout:
	./bin/master config/3_blackout.txt

meltdown:
	./bin/master config/4_meltdown.txt

valgrind $(file):
	valgrind --leak-check=full -s --show-leak-kinds=all --track-origins=yes --log-file=valgrind.log $(RUN)
