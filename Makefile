# Makefile for ML-RCS Scheduling Project

CXX = g++
CXXFLAGS = -std=c++11 -Wall -O2 -Wno-sign-compare -Wno-catch-value -Wno-unused-variable

# Gurobi 13.0.0 configuration
GUROBI_HOME = $(CURDIR)/gurobi1300/linux64
GUROBI_INCDIR = $(GUROBI_HOME)/include
GUROBI_LIBDIR = $(GUROBI_HOME)/lib

CXXFLAGS += -I$(GUROBI_INCDIR)
LDFLAGS += -L$(GUROBI_LIBDIR) -lgurobi_c++ -lgurobi130

# Target executable name
TARGET = mlrcs

# Source files
SOURCES = M11415069.cpp blif_parser.cpp list_scheduler.cpp ilp_scheduler.cpp
OBJECTS = $(SOURCES:.cpp=.o)
HEADERS = blif_parser.h list_scheduler.h ilp_scheduler.h

# Compilation rules
all: $(TARGET)

$(TARGET): $(OBJECTS)
	@echo "Linking $(TARGET)..."
	$(CXX) -o $@ $^ $(LDFLAGS) 
	@echo "✓ Build successful!"

%.o: %.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(OBJECTS) $(TARGET)
	@echo "✓ Clean done!"

.PHONY: all clean