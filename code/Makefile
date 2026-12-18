CXX ?= c++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Wpedantic -Wshadow -I.
LDFLAGS ?= -lsqlite3
LDLIBS ?=

SRC := $(wildcard src/*.cpp)
OBJ := $(patsubst src/%.cpp,build/%.o,$(SRC))
TEST_SRC := tests/test_rules.cpp
INTEGRATION_SRC := tests/test_integration.cpp
BIN := build/ticket_app
TEST_BIN := build/test_rules
INTEGRATION_BIN := build/test_integration
LIB_OBJ := $(filter-out build/main.o,$(OBJ))

.PHONY: all run demo test clean lint

all: $(BIN)

$(BIN): $(OBJ)
	$(CXX) $(CXXFLAGS) -o $@ $(OBJ) $(LDFLAGS)

build/%.o: src/%.cpp
	@mkdir -p build
	$(CXX) $(CXXFLAGS) -c -o $@ $<

$(TEST_BIN): $(TEST_SRC) $(LIB_OBJ)
	@mkdir -p build
	$(CXX) $(CXXFLAGS) -o $@ $(TEST_SRC) $(LIB_OBJ) $(LDFLAGS)

$(INTEGRATION_BIN): $(INTEGRATION_SRC) $(LIB_OBJ)
	@mkdir -p build
	$(CXX) $(CXXFLAGS) -o $@ $(INTEGRATION_SRC) $(LIB_OBJ) $(LDFLAGS)

test: $(TEST_BIN) $(INTEGRATION_BIN)
	./$(TEST_BIN)
	./$(INTEGRATION_BIN)

run: $(BIN)
	./$(BIN) --demo

demo: $(BIN)
	./$(BIN) --demo

lint:
	cpplint --linelength=80 src/*.cpp src/*.h

clean:
	rm -rf build
