# Rinse: host builds and tests. The FM-1 build is ./build.sh or CI (Tessera's platform, the tessera/ submodule).
test:
	@mkdir -p build
	$(CC) -O2 -w -ffp-contract=off -Itessera/firmware/src/x0x -o build/render tests/render.c -lm
	./build/render build
	python3 tests/app_host.py tests/app_test.c build/app_test
	./build/app_test
	python3 tools/cheatsheet.py --check
	./build/app_test day > /dev/null || true              # (for its pictures: the checks that start by night fail by day)
	python3 tests/app_host.py tests/scenes_test.c build/scenes_test
	./build/scenes_test
	./build/scenes_test day > /dev/null
	python3 tests/app_host.py tests/live_test.c build/live_test
	./build/live_test
	./build/live_test day > /dev/null
	node tests/send_dump.mjs build/sent
	python3 tests/app_host.py tests/send_test.c build/send_test
	./build/send_test
	node web/send_test.mjs
	python3 tests/about_qr_test.py
sim:
	web/sim/build.sh
break:
	python3 tools/make_break.py --wav build
web-test: break                                         # (numpy, scipy, node) the browser's encoder and baking in
	node web/break_test.mjs
	node web/loop_test.mjs
	node web/loud_test.mjs
.PHONY: test sim break web-test
