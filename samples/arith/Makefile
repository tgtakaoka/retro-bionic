.PHONY: all check clean

CSRCS=$(wildcard *.c)
CFLAGS=-O -Wall

CXXSRCS=$(wildcard *.cpp)
CXXINCS=$(wildcard *.hpp)
CXXFLAGS=-O -Wall

TESTS=$(CSRCS:%.c=%) $(CXXSRCS:%.cpp=%)

# K&R C.
imandel fmandel dmandel: CFLAGS += -std=gnu89 -include stdio.h -Wno-implicit-int -Wno-return-type

all: $(TESTS)

$(CXXSRCS:%.cpp=%.o) : $(CXXINCS)

# arith_ffp.golden is exact arithmetic's; ffp.hpp must give the same, and
# draw fmandel.golden.
check: arith_ffp fmandel_ffp
	./arith_ffp.py | cmp - arith_ffp.golden
	./arith_ffp < arith_ffp.golden | cmp - arith_ffp.golden
	./fmandel_ffp | cmp - fmandel.golden

clean:
	-rm -f *~ $(TESTS:%=%.o) $(TESTS)
