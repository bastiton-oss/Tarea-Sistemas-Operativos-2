CXX       := g++
CXXFLAGS  := -std=c++17 -O2 -Wall -Wextra -pthread -Isrc

SRC_DIR   := src
TARGET    := rw

SRCS := $(SRC_DIR)/rw.cpp \
        $(SRC_DIR)/monitor_rw.cpp \
        $(SRC_DIR)/monitor_fifo.cpp \
        $(SRC_DIR)/control_atomico_rw.cpp \
        $(SRC_DIR)/verificador.cpp

HDRS := $(SRC_DIR)/control_rw.h \
        $(SRC_DIR)/registro.h \
        $(SRC_DIR)/monitor_rw.h \
        $(SRC_DIR)/control_atomico_rw.h \
        $(SRC_DIR)/verificador.h

.PHONY: all tsan clean

all: $(TARGET)

$(TARGET): $(SRCS) $(HDRS)
	$(CXX) $(CXXFLAGS) $(SRCS) -o $(TARGET)
	
clean:
	rm -f $(TARGET) $(TSAN_BIN)