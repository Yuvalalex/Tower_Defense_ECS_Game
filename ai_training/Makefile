CXXFLAGS ?= -std=c++20 -O3 -march=native -ffast-math -fopenmp -Wall -Wextra
all: train evaluate test_sim
%: %.cpp sim.h net.h
	$(CXX) $(CXXFLAGS) $< -o $@
test: test_sim
	./test_sim
clean:
	rm -f train evaluate test_sim
.PHONY: all test clean
