CLEANFILES = skins2/default.vlt
MOSTLYCLEANFILES =
EXTRA_DIST =

LUA_MODULES = \
	lua/extensions/VLSub.lua \
	lua/intf/cli.lua \
	lua/intf/dummy.lua \
	lua/intf/dumpmeta.lua \
	lua/intf/luac.lua \
	lua/intf/modules/host.lua \
	lua/intf/telnet.lua \
	lua/meta/art/02_frenchtv.lua \
	lua/meta/art/03_lastfm.lua \
	lua/meta/art/01_googleimage.lua \
	lua/meta/art/00_musicbrainz.lua \
	lua/meta/reader/filename.lua \
	lua/modules/common.lua \
	lua/modules/dkjson.lua \
	lua/modules/sandbox.lua \
	lua/modules/simplexml.lua \
	lua/playlist/anevia_streams.lua \
	lua/playlist/anevia_xml.lua \
	lua/playlist/bbc_co_uk.lua \
	lua/playlist/cue.lua \
	lua/playlist/dailymotion.lua \
	lua/playlist/extreme.lua \
	lua/playlist/france2.lua \
	lua/playlist/jamendo.lua \
	lua/playlist/katsomo.lua \
	lua/playlist/koreus.lua \
	lua/playlist/lelombrik.lua \
	lua/playlist/newgrounds.lua \
	lua/playlist/pinkbike.lua \
	lua/playlist/rockbox_fm_presets.lua \
	lua/playlist/soundcloud.lua \
	lua/playlist/vimeo.lua \
	lua/playlist/vocaroo.lua \
	lua/playlist/twitch.lua \
	lua/playlist/zapiks.lua \
	lua/sd/fmc.lua \
	lua/sd/jamendo.lua \
	$(NULL)

LUA_MODULES_DOC = \
	lua/sd/icecast.lua \
	lua/sd/icast.lua \
	$(NULL)

LUA_MODULES_PKGDATA = \
	$(NULL)

desktopdir = $(datadir)/applications
if KDE_SOLID
desktop_DATA = ljt-classical.desktop ljt-classical-openbd.desktop ljt-classical-opendvd.desktop ljt-classical-openvcd.desktop ljt-classical-opencda.desktop
appdatadir = $(datarootdir)/metainfo
appdata_DATA = io.github.lthieman.LJTClassical.metainfo.xml
endif

EXTRA_DIST += ljt-classical.desktop.in ljt-classical.desktop.mimetypes
EXTRA_DIST += ljt-classical-openbd.desktop.in ljt-classical-opendvd.desktop.in ljt-classical-openvcd.desktop.in ljt-classical-opencda.desktop.in
CLEANFILES += $(desktop_DATA) $(appdata_DATA)

%.desktop: %.desktop.in $(top_builddir)/config.status
	$(AM_V_GEN)mimetypes="$$(sed 's/\s*#.*$$//g' $(srcdir)/ljt-classical.desktop.mimetypes | $(EGREP) -v '^$$' | tr "\n" ';')"; \
	sed \
		-e 's,\@bindir\@,$(bindir),g' \
		 -e "s,\@MIMETYPES\@,$$mimetypes,g" < "$<" > tmp-$@
	$(AM_V_at)$(DESKTOP_FILE_VALIDATE) tmp-$@
	$(AM_V_at)mv -f tmp-$@ $@

io.github.lthieman.LJTClassical.metainfo.xml: io.github.lthieman.LJTClassical.metainfo.xml.in
	$(AM_V_GEN)$(MSGFMT) --xml --template "$<" -d "$(top_srcdir)/po" \
			-o "$@.tmp" || \
		cp $< $@.tmp
	$(AM_V_at)mv -f "$@.tmp" "$@"

iconsdatadir = $(datadir)/icons/hicolor
icons16dir = $(iconsdatadir)/16x16/apps
icons32dir = $(iconsdatadir)/32x32/apps
icons48dir = $(iconsdatadir)/48x48/apps
icons128dir = $(iconsdatadir)/128x128/apps
icons256dir = $(iconsdatadir)/256x256/apps

if !HAVE_WIN32
dist_pkgdata_DATA = icons/vlc.ico
dist_icons16_DATA = icons/16x16/ljt-classical.png
dist_icons32_DATA = icons/32x32/ljt-classical.png
dist_icons48_DATA = icons/48x48/ljt-classical.png
dist_icons128_DATA = icons/128x128/ljt-classical.png
dist_icons256_DATA = icons/256x256/ljt-classical.png

nobase_dist_pkgdata_SCRIPTS = \
	utils/audio-vlc-default.sh \
	utils/video-vlc-default.sh \
	$(NULL)
endif

EXTRA_DIST += \
	$(skins2_default_vlt_FILES) \
	$(DIST_icons) \
	$(DIST_http_lua) \
	$(DIST_solid)

nobase_pkgdata_DATA =
nobase_pkglibexec_SCRIPTS =
nobase_dist_pkgdata_DATA =
if BUILD_SKINS
nobase_pkgdata_DATA += skins2/default.vlt
nobase_dist_pkgdata_DATA += $(DIST_skins2)
endif
if KDE_SOLID
soliddata_DATA = $(DIST_solid)
endif

DIST_icons = \
	vlc512x512.png

DIST_skins2 = \
	skins2/fonts/FreeSans.ttf \
	skins2/fonts/FreeSansBold.ttf \
	skins2/skin.dtd \
	skins2/skin.catalog \
	skins2/winamp2.xml

skins2_default_vlt_FILES = \
	skins2/default/theme.xml \
	skins2/default/subX/about.png \
	skins2/default/subX/eq.png \
	skins2/default/subX/font.otf \
	skins2/default/subX/main.png \
	skins2/default/subX/playtreeglyphs.png \
	skins2/default/subX/pl.png \
	skins2/default/subX/sysbuttons.png \
	skins2/default/subX/vol_anim.png \
	skins2/default/subX/vol_slider.png

skins2/default.vlt: $(skins2_default_vlt_FILES)
	$(AM_V_at)$(MKDIR_P) "skins2"
	$(AM_V_at)rm -f -- skins2/default.vlt.tmp
	$(AM_V_GEN)tarowner="--owner=root --group=root"; \
	if test "`uname -s`" = "Darwin"; then tarowner=""; fi; \
	GZIP=--no-name \
	tar cvvzf skins2/default.vlt.tmp \
		--format=ustar $$tarsort \
		$$tarowner --directory="$(srcdir)/skins2" \
		$$(cd "$(srcdir)/skins2" && find default/ -type f | LC_ALL=C sort)
	$(AM_V_at)mv -f -- skins2/default.vlt.tmp skins2/default.vlt

#
# LUA
#
luac_verbose = $(luac_verbose_$(V))
luac_verbose_ = $(luac_verbose_$(AM_DEFAULT_VERBOSITY))
luac_verbose_0 = @echo "  LUAC     $@";

.lua.luac:
	$(AM_V_at)for f in $(EXTRA_DIST); do \
		test "$(srcdir)" = . || f="$(srcdir)/$$f"; \
		if test $$f = $<; then \
			exit 0; \
		fi; \
	done; \
	echo "Attempt to byte-compile unknown file: $(<)!"; \
	exit 1
	$(AM_V_at)$(MKDIR_P) "$$(dirname '$@')"
	$(luac_verbose)$(LUAC) -o $@ $<

if BUILD_LUA
nobase_pkglibexec_SCRIPTS += $(LUA_MODULES:%.lua=%.luac)
MOSTLYCLEANFILES += $(LUA_MODULES:%.lua=%.luac)
nobase_doc_DATA = \
	lua/README.txt \
	lua/extensions/README.txt \
	lua/intf/README.txt \
	lua/intf/dumpmeta.lua \
	lua/meta/README.txt \
	lua/meta/art/README.txt \
	lua/meta/art/01_googleimage.lua \
	lua/meta/fetcher/README.txt \
	lua/meta/reader/README.txt \
	lua/meta/reader/filename.lua \
	lua/playlist/README.txt \
	lua/sd/README.txt \
	$(LUA_MODULES_DOC) \
	$(NULL)

nobase_dist_pkgdata_DATA += \
	ljtweb/index.html \
	ljtweb/style.css \
	ljtweb/app.js \
	ljtweb/manifest.webmanifest \
	ljtweb/favicon.png \
	ljtweb/icon-128.png \
	ljtweb/icon-256.png \
	$(NULL)

nobase_dist_pkgdata_DATA += \
	$(LUA_MODULES_PKGDATA) \
	$(NULL)

endif
MOSTLYCLEANFILES += $(nobase_pkgdata_DATA)

EXTRA_DIST += \
	lua/README.txt \
	lua/extensions/README.txt \
	lua/intf/README.txt \
	lua/meta/README.txt \
	lua/meta/art/README.txt \
	lua/meta/fetcher/README.txt \
	lua/meta/reader/README.txt \
	lua/playlist/README.txt \
	lua/sd/README.txt \
	$(LUA_MODULES) \
	$(LUA_MODULES_DOC) \
	$(LUA_MODULES_PKGDATA) \
	$(NULL)

DIST_solid = \
	solid/ljt-classical-openbd.desktop \
	solid/ljt-classical-opencda.desktop \
	solid/ljt-classical-opendvd.desktop \
	solid/ljt-classical-openvcd.desktop

EXTRA_DIST += \
        hrtfs/dodeca_and_7channel_3DSL_HRTF.sofa
