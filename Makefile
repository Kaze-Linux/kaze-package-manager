# Interactive Makefile for compiling a custom package manager
# Like: ./dist/<yourname>

CC = gcc
SRC = kpm.c
BUILD_DIR = dist
CFLAGS = -O2 -Wall -Wextra

.PHONY: all menu build clean

all: menu

menu:
	@clear
	@echo "==========================================="
	@echo "      KAZE PACKAGE MANAGER CONFIGURATOR     "
	@echo "==========================================="
	@echo ""
	@echo "1) Build new package manager"
	@echo "2) Clean previous builds"
	@echo "3) Exit"
	@echo ""
	@read -p "Enter your choice [1-3]: " choice; \
	case $$choice in \
		1) $(MAKE) build;; \
		2) $(MAKE) clean;; \
		3) echo "Goodbye!"; exit 0;; \
		*) echo "Invalid option"; sleep 1; $(MAKE) menu;; \
	esac

build:
	@clear
	@echo "-------------------------------------------"
	@echo "     BUILD CUSTOM PACKAGE MANAGER"
	@echo "-------------------------------------------"
	@read -p "Enter your package manager name: " name; \
	if [ -z "$$name" ]; then \
		echo "❌ Error: Name cannot be empty."; \
		sleep 1; $(MAKE) menu; \
	else \
		mkdir -p $(BUILD_DIR); \
		echo "🔧 Compiling $(SRC) -> $(BUILD_DIR)/$$name ..."; \
		$(CC) $(CFLAGS) $(SRC) -o $(BUILD_DIR)/$$name; \
		if [ $$? -eq 0 ]; then \
			echo "✅ Build successful!"; \
			echo "Run it: ./$(BUILD_DIR)/$$name"; \
		else \
			echo "❌ Compilation failed."; \
		fi; \
		echo ""; \
		read -p "Press Enter to return to menu..." dummy; \
		$(MAKE) menu; \
	fi

clean:
	@clear
	@echo "🧹 Cleaning previous builds..."
	@rm -rf $(BUILD_DIR)
	@echo "✅ All clean!"
	@read -p "Press Enter to return to menu..." dummy; \
	$(MAKE) menu
