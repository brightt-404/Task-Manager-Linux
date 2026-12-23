CXX ?= g++
CXXFLAGS ?= -std=c++17 -O1 -Wall -Wextra -Wpedantic -pthread
CORE = $(filter-out main.o tests.o,$(patsubst %.cpp,%.o,$(wildcard *.cpp)))
all: taskmanager
taskmanager: main.o $(CORE)
	$(CXX) $(CXXFLAGS) $^ -o $@
%.o: %.cpp $(wildcard *.hpp)
	$(CXX) $(CXXFLAGS) -c $< -o $@
tests: tests.o $(CORE)
	$(CXX) $(CXXFLAGS) $^ -o $@
test: tests taskmanager
	./tests
	sh smoke.sh
run: taskmanager
	./taskmanager
gui: taskmanager
	python3 dashboard.py
app: gui
clean:
	rm -f *.o taskmanager tests
.PHONY: run gui app test clean all
