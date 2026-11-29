# Copyright Lewis James Seals Jr. Do not remove.
CXX ?= g++
CXXFLAGS ?= -std=c++20 -O2 -Wall -Wextra -Wpedantic -Iinclude
SAN ?=
HAVE_CURL := $(shell pkg-config --exists libcurl 2>/dev/null && echo 1)
ifeq ($(HAVE_CURL),1)
CXXFLAGS += -DCMA_HAVE_CURL $(shell pkg-config --cflags libcurl)
LDLIBS := $(shell pkg-config --libs libcurl)
endif
LIB := src/shell.cpp src/command_policy.cpp src/tools.cpp src/git_safety.cpp src/constraints.cpp src/skills.cpp src/llm.cpp src/agent.cpp src/mentor.cpp src/exercise.cpp src/exercise_bank.cpp src/anthropic.cpp src/prompts.cpp src/local.cpp
all: build/cma build/cma_tests
build/cma: $(LIB) src/main.cpp include/cma/*.hpp
	@mkdir -p build && $(CXX) $(CXXFLAGS) $(SAN) $(LIB) src/main.cpp -o $@ $(LDLIBS)
build/cma_tests: $(LIB) tests/test_main.cpp include/cma/*.hpp
	@mkdir -p build && $(CXX) $(CXXFLAGS) $(SAN) $(LIB) tests/test_main.cpp -o $@ $(LDLIBS)
test: build/cma_tests
	./build/cma_tests
asan:
	$(MAKE) clean && $(MAKE) test SAN="-fsanitize=address,undefined -fno-omit-frame-pointer -g"
clean:
	rm -rf build
.PHONY: all test asan clean
