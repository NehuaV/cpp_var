default:
	make build
	make run

build:
	clang++ -std=c++23 -o main main.cpp

run:
	./main

clean:
	rm -f main