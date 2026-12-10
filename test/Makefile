S = ../src/taicfg.c
run: $(S) test.c ../src/taicfg.h sample_tai_config.txt
	cc -std=gnu11 -Wall -Wextra -g -fsanitize=address,undefined -o $(TMPDIR)/pm_test test.c $(S)
	cd "$(CURDIR)" && $(TMPDIR)/pm_test
