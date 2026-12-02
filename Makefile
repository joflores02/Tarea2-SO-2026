CXX = g++
CXXFLAGS = -std=c++17 -O2 -Wall -Wextra -pthread
FUENTES = rw.cpp monitor_rw.cpp control_atomico_rw.cpp verificador.cpp
CABECERAS = control_rw.h monitor_rw.h control_atomico_rw.h verificador.h

.PHONY: all clean

all: rw

rw: $(FUENTES) $(CABECERAS)
	$(CXX) $(CXXFLAGS) $(FUENTES) -o $@

clean:
	$(RM) rw
