CC ?= cc
CFLAGS ?= -O2 -Wall -Wextra -fPIC
LDFLAGS_SO = -shared -ldl -lasound -lm
LDFLAGS_TEST = -lm

.PHONY: all test clean
all: libpipedal_capture_lpf.so test_lpf
	chmod +x eq install-system-eq.sh

libpipedal_capture_lpf.so: pipedal_capture_lpf.c lpf.c lpf.h
	$(CC) $(CFLAGS) -o $@ pipedal_capture_lpf.c lpf.c $(LDFLAGS_SO)

test_lpf: test_lpf.c lpf.c lpf.h
	$(CC) $(CFLAGS) -o $@ test_lpf.c lpf.c $(LDFLAGS_TEST)

test: test_lpf
	./test_lpf

clean:
	rm -f libpipedal_capture_lpf.so test_lpf
