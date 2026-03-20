CXX      = g++
CXXFLAGS = -O2 -Wall -std=c++11
LDFLAGS  = -lpthread
TARGET   = norecoil
SOURCES  = main.cpp kmlib/kmboxNet.cpp
OBJECTS  = $(SOURCES:.cpp=.o)

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LDFLAGS)

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c -o $@ $<

clean:
	rm -f $(TARGET) $(OBJECTS)

.PHONY: all clean
