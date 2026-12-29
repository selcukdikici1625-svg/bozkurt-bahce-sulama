AJ ?= ArduinoJson/src
CXXFLAGS = -std=c++17 -O1 -g -Wall -Wextra -Wno-missing-field-initializers -I$(AJ)
hepsi: test_c sim
test_c: test.cpp sahte.h ../BozkurtMerkez/cekirdek.cpp ../BozkurtMerkez/cekirdek.h
	$(CXX) $(CXXFLAGS) -fsanitize=address,undefined test.cpp ../BozkurtMerkez/cekirdek.cpp -o $@
sim: sim.cpp sahte.h ../BozkurtMerkez/cekirdek.cpp ../BozkurtMerkez/cekirdek.h
	$(CXX) $(CXXFLAGS) sim.cpp ../BozkurtMerkez/cekirdek.cpp -o $@
