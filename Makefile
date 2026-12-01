# -*- Mode: makefile-gmake -*-
.PHONY: all clean install test

all:
	@$(MAKE) -C src $@

test:
	@$(MAKE) -C unit $@

install:
	@$(MAKE) -C src $@
	@$(MAKE) -C tools $@

clean:
	@$(MAKE) -C src $@
	@$(MAKE) -C lib $@
	@$(MAKE) -C tools $@
	@$(MAKE) -C unit $@
	rm -f *~ rpm/*~

.DEFAULT:
	@$(MAKE) -C src $@
	@$(MAKE) -C tools $@
