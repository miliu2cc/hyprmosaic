# Force-include the same Hyprland compatibility header as the main Makefile.
CXXFLAGS := $(filter-out -g -include src/core/HyprCompat.hpp,$(CXXFLAGS)) -g0
.build/HyprCompat.hpp.gch: src/core/HyprCompat.hpp
	@mkdir -p .build
	cp $< .build/HyprCompat.hpp
	$(CXX) $(CXXFLAGS) -x c++-header .build/HyprCompat.hpp -o $@

$(OBJS): .build/HyprCompat.hpp.gch
$(OBJS): private CXXFLAGS += -include .build/HyprCompat.hpp
