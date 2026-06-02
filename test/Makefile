CC ?= cc
CFLAGS = -std=c11 -O2 -Wall -Wextra -I../firmware/main -I.
LDLIBS = -lm
SRC = ../firmware/main
TESTS = test_dsp_core test_features test_diagnostic test_baseline_blob test_telemetry_json

all: $(TESTS) run

test_dsp_core: test_dsp_core.c ref_fft.c $(SRC)/dsp_core.c
	$(CC) $(CFLAGS) $^ -o $@ $(LDLIBS)
test_features: test_features.c ref_fft.c $(SRC)/dsp_core.c $(SRC)/features.c
	$(CC) $(CFLAGS) $^ -o $@ $(LDLIBS)
test_diagnostic: test_diagnostic.c $(SRC)/diagnostic.c
	$(CC) $(CFLAGS) $^ -o $@ $(LDLIBS)
test_baseline_blob: test_baseline_blob.c $(SRC)/baseline_blob.c $(SRC)/diagnostic.c
	$(CC) $(CFLAGS) $^ -o $@ $(LDLIBS)
test_telemetry_json: test_telemetry_json.c $(SRC)/telemetry_json.c $(SRC)/diagnostic.c $(SRC)/features.c
	$(CC) $(CFLAGS) $^ -o $@ $(LDLIBS)

run: $(TESTS)
	@set -e; for t in $(TESTS); do echo "== $$t =="; ./$$t; done

clean:
	rm -f $(TESTS)
.PHONY: all run clean
