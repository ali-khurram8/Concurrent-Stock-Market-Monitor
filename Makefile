# =====================================================================
#  Makefile — Concurrent Stock Market Monitoring System
#  CS-2006 Operating Systems Semester Project
# =====================================================================

CXX        := g++
BASE_FLAGS := -std=c++14 -Wall -Wextra -O2 -Iinclude
GTK_FLAGS  := $(shell pkg-config --cflags gtk+-3.0 2>/dev/null)
GTK_LIBS   := $(shell pkg-config --libs gtk+-3.0 2>/dev/null)

SRC_DIR    := src
OBJ_DIR    := build
BIN_GUI    := stock_monitor
BIN_CLI    := stock_monitor_cli

# Shared backend objects (used by both GUI and CLI)
CORE_SRCS  := $(SRC_DIR)/StockDatabase.cpp $(SRC_DIR)/Logger.cpp $(SRC_DIR)/ThreadManager.cpp
CORE_OBJS  := $(patsubst $(SRC_DIR)/%.cpp, $(OBJ_DIR)/%.o, $(CORE_SRCS))

# Default target builds GUI
all: $(BIN_GUI)

# ---- GUI build ----
$(BIN_GUI): $(CORE_OBJS) $(OBJ_DIR)/main.o
	$(CXX) $^ -o $@ $(GTK_LIBS) -lpthread
	@echo ""
	@echo "Build successful -> ./$(BIN_GUI)"
	@echo "Run with: ./$(BIN_GUI)"

$(OBJ_DIR)/main.o: $(SRC_DIR)/main.cpp | $(OBJ_DIR)
	$(CXX) $(BASE_FLAGS) $(GTK_FLAGS) -c $< -o $@

# ---- CLI build (works without GTK) ----
cli: $(BIN_CLI)

$(BIN_CLI): $(CORE_OBJS) $(OBJ_DIR)/main_cli.o
	$(CXX) $^ -o $@ -lpthread
	@echo ""
	@echo "Build successful -> ./$(BIN_CLI)"
	@echo "Run with: ./$(BIN_CLI)"

$(OBJ_DIR)/main_cli.o: $(SRC_DIR)/main_cli.cpp | $(OBJ_DIR)
	$(CXX) $(BASE_FLAGS) -c $< -o $@

# ---- Shared backend object rule ----
$(OBJ_DIR)/%.o: $(SRC_DIR)/%.cpp | $(OBJ_DIR)
	$(CXX) $(BASE_FLAGS) -c $< -o $@

$(OBJ_DIR):
	@mkdir -p $(OBJ_DIR)
	@mkdir -p logs

clean:
	rm -rf $(OBJ_DIR) $(BIN_GUI) $(BIN_CLI)
	@echo "Cleaned build artifacts"

run: $(BIN_GUI)
	./$(BIN_GUI)

run-cli: $(BIN_CLI)
	./$(BIN_CLI)

# Quick installer for required packages (Ubuntu / Debian)
install-deps:
	sudo apt-get update
	sudo apt-get install -y build-essential pkg-config libgtk-3-dev

.PHONY: all cli clean run run-cli install-deps
