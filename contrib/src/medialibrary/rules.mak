# LJT-Classical: build our fork (works, composers, categories) instead of upstream.
# MEDIALIBRARY_VERSION is a commit of https://github.com/lthieman/medialibrary;
# when bumping it, update SHA512SUMS (sha512sum of the GitHub archive tarball).
MEDIALIBRARY_VERSION := d122360edcb918b07dc069b70ffd4c569a40f308
MEDIALIBRARY_URL := https://github.com/lthieman/medialibrary/archive/$(MEDIALIBRARY_VERSION).tar.gz

ifndef HAVE_WINSTORE
PKGS += medialibrary
endif
ifeq ($(call need_pkg,"medialibrary >= 0.15.0 medialibrary < 0.16.0"),)
PKGS_FOUND += medialibrary
endif

DEPS_medialibrary = sqlite $(DEPS_sqlite)

$(TARBALLS)/medialibrary-$(MEDIALIBRARY_VERSION).tar.gz:
	$(call download_pkg,$(MEDIALIBRARY_URL),medialibrary)

.sum-medialibrary: medialibrary-$(MEDIALIBRARY_VERSION).tar.gz

medialibrary: medialibrary-$(MEDIALIBRARY_VERSION).tar.gz .sum-medialibrary
	$(UNPACK)
	$(MOVE)

.medialibrary: medialibrary crossfile.meson
	$(MESONCLEAN)
	$(MESON) -Dlibvlc=disabled -Dtests=disabled -Dlibtool_workaround=true
	+$(MESONBUILD)
	touch $@
