all: main

run: main
	./main

main: main.c myHTTP.h
	cc main.c -o main -g3 -O0
