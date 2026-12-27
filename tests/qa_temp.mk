# Standalone SDK benchmarks bypass the project's top-level Makefile.
export TMPDIR := $(CURDIR)/build/qa-temp
export TMP := $(TMPDIR)
export TEMP := $(TMPDIR)
ifeq ($(shell test ! -L "$(CURDIR)/build" && test ! -L "$(TMPDIR)" && mkdir -p "$(TMPDIR)" && test -w "$(TMPDIR)" && echo ready),)
$(error Cannot use $(TMPDIR) for benchmark scratch)
endif
