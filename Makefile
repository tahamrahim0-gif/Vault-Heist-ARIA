CXX ?= g++
CXXFLAGS ?= -std=c++17 -O2

all: vaultheist

# Galaxy Map needs sfml-audio (sounds are generated in code). No audio library?  make NOAUDIO=1
SFMLLIBS = -lsfml-graphics -lsfml-window -lsfml-system
ifeq ($(NOAUDIO),1)
CXXFLAGS += -DVH_NO_AUDIO
else
SFMLLIBS += -lsfml-audio
endif

vaultheist: main.cpp aria.hpp gfx.hpp levels.hpp sfml_backend.hpp sfml_fx.hpp sfml_audio.hpp galaxy.hpp galaxy_flow.hpp briefing.hpp notebook.hpp DS.hpp vault.hpp | unpack
	$(CXX) $(CXXFLAGS) main.cpp -o vaultheist $(SFMLLIBS)

tests: tests.cpp DS.hpp vault.hpp
	$(CXX) $(CXXFLAGS) tests.cpp -o tests

bench: bench.cpp DS.hpp vault.hpp
	$(CXX) $(CXXFLAGS) bench.cpp -o bench

test: tests
	./tests | tee test_report.txt

benchmark: bench
	./bench | tee bench_results.txt

.PHONY: all test benchmark

.PHONY: unpack
unpack:
	sh unpack.sh
