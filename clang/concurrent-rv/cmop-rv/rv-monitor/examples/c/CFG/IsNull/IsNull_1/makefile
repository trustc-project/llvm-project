# Makefile

CC = gcc
CXX = g++
CFLAGS = -Wall -Wextra -g
CXXFLAGS = $(CFLAGS)
LDFLAGS = -lstdc++

TARGET = test

all: $(TARGET)

$(TARGET): IsNull_1.c __RVC_IsNull_Monitor.cc
    $(CXX) $(CXXFLAGS) -o $@ $^ $(LDFLAGS)

.PHONY: clean
clean:
    rm -f $(TARGET)
