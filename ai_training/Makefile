INCLUDES = -I../src -I../third_party/bagel
GAME = ../src/GradeDefense.cpp ../src/Systems.cpp ../src/Game.cpp ../src/Lecturer.cpp
HEADERS = sim.h net.h $(wildcard ../src/*.h)
ifeq ($(shell uname),Darwin)
# Apple's compiler has no OpenMP of its own: brew install libomp
OMP ?= $(shell brew --prefix libomp)
OPENMP = -Xpreprocessor -fopenmp -I$(OMP)/include -L$(OMP)/lib -lomp
else
OPENMP = -fopenmp
endif
CXXFLAGS ?= -std=c++20 -O3 -march=native -ffast-math -Wall -Wextra
all: train evaluate test_sim evaluate_game
train evaluate: %: %.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS) $(INCLUDES) $< $(OPENMP) -o $@
# These two run the game itself.
test_sim evaluate_game: %: %.cpp $(GAME) $(HEADERS)
	$(CXX) $(CXXFLAGS) $(INCLUDES) -I. $< $(GAME) -o $@
test: test_sim
	./test_sim
clean:
	rm -f train evaluate test_sim evaluate_game
.PHONY: all test clean measure
# 400 games in the game itself, in 4 processes: make measure NET=../res/lecturer.bin (or NET=none) CALL=0
NET ?= ../res/lecturer.bin
CALL ?= 0
measure: evaluate_game
	@printf '%s\n' 0 100 200 300 | xargs -P 4 -I{} ./evaluate_game $(NET) {} 100 $(CALL) \
	| awk '{g+=$$1; w+=$$2; a+=$$3} END {printf "$(NET), call at $(CALL)s: %d games, %.1f%% won, average %.1f\n", g, 100*w/g, a/g}'
