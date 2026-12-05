NAME := lgl-luciole
SPEC := packaging/$(NAME).spec
VERSION := $(shell awk '/^Version:/ { print $$2; exit }' $(SPEC))
SOURCE_ARCHIVE := $(NAME)-$(VERSION).tar.gz
SOURCE_FILES := VERSION meson.build meson_options.txt assets docs lib lgl nix packaging src tests tools \
	LICENSE README.md CONTRIBUTING.md MAINTAINERS.md PACKAGING.md SCOPE.md \
	default.nix flake.nix flake.lock justfile lefthook.yml

.DEFAULT_GOAL := srpm

outdir ?= $(CURDIR)/result
RPMBUILD ?= rpmbuild

.PHONY: source srpm rpm clean

source:
	@test -n "$(VERSION)" || { echo "Could not read Version from $(SPEC)"; exit 1; }
	tar --create --gzip \
		--file=$(SOURCE_ARCHIVE).tmp \
		--sort=name \
		--owner=0 --group=0 --numeric-owner \
		--exclude='build-*' --exclude='result' --exclude='results' \
		--transform='s,^,$(NAME)-$(VERSION)/,' \
		$(SOURCE_FILES)
	mv $(SOURCE_ARCHIVE).tmp $(SOURCE_ARCHIVE)

srpm: source
	mkdir -p $(outdir)
	$(RPMBUILD) -bs $(SPEC) \
		--define "_sourcedir $(CURDIR)" \
		--define "_srcrpmdir $(abspath $(outdir))"

rpm: source
	mkdir -p $(outdir)
	$(RPMBUILD) -ba $(SPEC) \
		--define "_sourcedir $(CURDIR)" \
		--define "_srcrpmdir $(abspath $(outdir))" \
		--define "_rpmdir $(abspath $(outdir))"

clean:
	rm -f $(SOURCE_ARCHIVE) $(SOURCE_ARCHIVE).tmp
