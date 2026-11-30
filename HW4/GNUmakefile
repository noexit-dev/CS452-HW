prog=wam

#include source code file
SRCS=wam.cpp

#dynamic flags to automatically adapt to Wayland
ccflags=-pthread $(shell fltk-config --cxxflags)
ldflags=-pthread $(shell fltk-config --ldflags) -lX11

ld=g++

include ../GNUmakefile
