# Simple Makefile for Windows System Resource Monitor
# Using MinGW GCC

CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -O2 -DWIN32_LEAN_AND_MEAN -DNOMINMAX -D_WIN32_WINNT=0x0A00
INCLUDES = -Isrc -Isrc/core -Isrc/ui -Isrc/utils -Isrc/gui -Iexternal
LIBS = -lkernel32 -luser32 -lpsapi -lpdh -lws2_32 -liphlpapi -ladvapi32 -ld3d11 -ldxgi

# Directories
SRCDIR = src
BUILDDIR = build/obj
TARGET = SystemResourceMonitor.exe

# Source files
CORE_SOURCES = $(SRCDIR)/core/metrics.cpp \
               $(SRCDIR)/core/proc_enum.cpp \
               $(SRCDIR)/core/process_actions.cpp \
               $(SRCDIR)/core/process_dependency_analyzer.cpp \
               $(SRCDIR)/core/process_watchdog.cpp

UTILS_SOURCES = $(SRCDIR)/utils/logger.cpp \
				$(SRCDIR)/utils/json_helper.cpp \
				$(SRCDIR)/utils/windows_helper.cpp

UI_SOURCES = $(SRCDIR)/ui/dashboard.cpp \
             $(SRCDIR)/ui/dashboard_extended.cpp

APP_SOURCES = $(SRCDIR)/main.cpp \
              $(SRCDIR)/application.cpp

GUI_SOURCES = $(SRCDIR)/gui/gui_loop.cpp $(SRCDIR)/gui/imgui_backend_dx11.cpp

ALL_SOURCES = $(CORE_SOURCES) $(UTILS_SOURCES) $(UI_SOURCES) $(APP_SOURCES)

ifeq ($(USE_IMGUI),1)
CXXFLAGS += -DUSE_IMGUI
ALL_SOURCES += $(GUI_SOURCES)
endif

# Object files
OBJECTS = $(ALL_SOURCES:$(SRCDIR)/%.cpp=$(BUILDDIR)/%.o)

# Default target
all: $(TARGET)

# Link target
$(TARGET): $(OBJECTS)
	@echo "Linking $(TARGET)..."
	$(CXX) $(OBJECTS) -o $@ $(LIBS)
	@echo "Build complete: $(TARGET)"

# Compile source files
$(BUILDDIR)/%.o: $(SRCDIR)/%.cpp
	@echo "Compiling $<..."
	@if not exist "$(dir $@)" mkdir "$(dir $@)"
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

# Clean
clean:
	@echo "Cleaning build files..."
	@if exist "$(BUILDDIR)" rmdir /S /Q "$(BUILDDIR)"
	@if exist "$(TARGET)" del /F /Q "$(TARGET)"

# Rebuild
rebuild: clean all

# Debug build
debug: CXXFLAGS += -g -DDEBUG
debug: all

# Run the application
run: $(TARGET)
	./$(TARGET)

# Print variables for debugging
print-vars:
	@echo "CXX: $(CXX)"
	@echo "CXXFLAGS: $(CXXFLAGS)"
	@echo "INCLUDES: $(INCLUDES)"
	@echo "LIBS: $(LIBS)"
	@echo "SOURCES: $(ALL_SOURCES)"
	@echo "OBJECTS: $(OBJECTS)"

.PHONY: all clean rebuild debug run print-vars