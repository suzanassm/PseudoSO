CXX ?= c++
AR ?= ar
CPPFLAGS += -Iinclude
CXXFLAGS ?= -std=c++11 -Wall -Wextra -Wpedantic -O2

BUILD_DIR := build
SOURCES := $(filter-out src/main.cpp,$(wildcard src/*.cpp))
OBJECTS := $(patsubst src/%.cpp,$(BUILD_DIR)/%.o,$(SOURCES))
LIBRARY := $(BUILD_DIR)/libpseudoso.a
TEST_NAMES := fila memoria arquivos recursos entrada_processos despachante
TESTS := $(addprefix $(BUILD_DIR)/teste_,$(TEST_NAMES))

.PHONY: all test test-files dispatcher clean

all: dispatcher

$(LIBRARY): $(OBJECTS)
	$(AR) rcs $@ $^

$(BUILD_DIR)/%.o: src/%.cpp
	mkdir -p $(BUILD_DIR)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@

$(BUILD_DIR)/teste_%: testes/teste_%.cpp $(LIBRARY) $(wildcard include/*.hpp)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP $< $(LIBRARY) $(LDFLAGS) $(LDLIBS) -o $@

test: $(TESTS) dispatcher
	@set -e; for test_binary in $(TESTS); do ./$$test_binary; done
	sh testes/teste_cli.sh ./$(BUILD_DIR)/dispatcher

test-files: $(BUILD_DIR)/teste_arquivos
	./$(BUILD_DIR)/teste_arquivos

dispatcher: $(BUILD_DIR)/dispatcher

$(BUILD_DIR)/dispatcher: $(BUILD_DIR)/main.o $(LIBRARY)
	$(CXX) $(CXXFLAGS) $^ $(LDFLAGS) $(LDLIBS) -o $@

clean:
	$(RM) -r $(BUILD_DIR)

-include $(OBJECTS:.o=.d) $(BUILD_DIR)/main.d $(TESTS:=.d)
