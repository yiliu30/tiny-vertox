CXX ?= g++
VERILATOR ?= verilator
CXXFLAGS ?= -O2 -g -Wall -Wextra -Werror -std=c++17
BUILD := build
RTL_BUILD := $(abspath $(BUILD)/rtl)

.PHONY: all test test-model test-rtl lint clean
all: test-model

test: test-model test-rtl

test-model: $(BUILD)/test_model
	./$(BUILD)/test_model

$(BUILD)/test_model: tests/test_model.cpp tests/test_cases.hpp model/warp_selector.hpp
	mkdir -p $(BUILD)
	$(CXX) $(CXXFLAGS) -I. $< -o $@

lint:
	$(VERILATOR) --lint-only -Wall --top-module warp_selector rtl/warp_selector.sv

test-rtl: $(RTL_BUILD)/Vwarp_selector
	$(RTL_BUILD)/Vwarp_selector

$(RTL_BUILD)/Vwarp_selector: rtl/warp_selector.sv tests/test_rtl.cpp tests/test_cases.hpp model/warp_selector.hpp
	mkdir -p $(RTL_BUILD)
	$(VERILATOR) --cc --exe --build -Wall --top-module warp_selector \
		--Mdir $(RTL_BUILD) -CFLAGS "-std=c++17 -I$(CURDIR)" \
		$(abspath rtl/warp_selector.sv) $(abspath tests/test_rtl.cpp)

clean:
	rm -rf $(BUILD)
