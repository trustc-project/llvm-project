#!/bin/bash
cmop -v -d . /home/yaojq/fuzzMOP/rv-monitor/stack.mop
rv-monitor -c  -p  -afl stack.rvm
clang++  -O3  -fPIC -c  *.cc
ar -r -o libaspect.a *.o
echo "The aspect library  have been generated."
