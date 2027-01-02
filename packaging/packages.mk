# Targets for players and packages. The Makefile takes them in with one line:   -include packaging/packages.mk
# (docs/release.md). Everything goes into build/; nothing is uploaded.

# A fresh clone has no disassembly yet: `make pc window` then makes it first (python3 and the ROM are enough,
# no assembler). Only when the file is missing: nothing is regenerated behind anybody's back.
build/disasm.json:
	$(MAKE) disasm

# The packages for players, checked for leaks and played on both systems: build/packages/
packages:
	$(PY) packaging/make_packages.py
# The leak check of the finished packages alone; its own test, with a planted leak of each kind
leak-check:
	$(PY) packaging/leak_check.py build/packages/dkc3-*.tar.gz build/packages/dkc3-*.zip
leak-check-plants:
	$(PY) packaging/leak_check.py --plant build/packages/dkc3-linux-x86_64.tar.gz
# Every file that git would take: the ROM's contents in any form, tables, private things, licences
audit:
	$(PY) packaging/audit.py

# Is anything of the ROM in the files git would take?
rom-check:
	$(PY) packaging/rom_check.py $(BASEROM) $$(git ls-files --cached --others --exclude-standard)
.PHONY: rom-check packages leak-check leak-check-plants audit
