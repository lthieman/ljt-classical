lua_dep = dependency(
  [
    'lua', 'Lua',
    'lua-5.4', 'lua54',
    'lua-5.3', 'lua53',
    'lua-5.2', 'lua52',
    'lua-5.1', 'lua51',
  ],
  version: '>=5.1', required: false)

if get_option('lua').enabled() and not lua_dep.found()
  error('Could not find lua. Lua is needed for some interfaces (rc, telnet, http) as well as many other custom scripts. Use -Dlua=disabled to ignore this error.')
endif

lua_sources = files(
    'extension.c',
    'extension.h',
    'extension_thread.c',
    'intf.c',
    'meta.c',
    'stream_filter.c',
    'services_discovery.c',
    'vlc.c',
    'vlc.h',
    'libs.h',
    'libs/configuration.c',
    'libs/equalizer.c',
    'libs/gettext.c',
    'libs/dialog.c',
    'libs/httpd.c',
    'libs/input.c',
    'libs/input.h',
    'libs/messages.c',
    'libs/misc.c',
    'libs/misc.h',
    'libs/net.c',
    'libs/objects.c',
    'libs/osd.c',
    'libs/playlist.c',
    'libs/sd.c',
    'libs/stream.c',
    'libs/strings.c',
    'libs/tcp.c',
    'libs/variables.c',
    'libs/variables.h',
    'libs/video.c',
    'libs/vlm.c',
    'libs/volume.c',
    'libs/xml.c',
    'libs/io.c',
    'libs/errno.c',
    'libs/rand.c',
    'libs/renderers.c',
    'libs/medialibrary.c',
)

if host_system == 'windows'
  lua_sources += files('libs/win.c')
endif

vlc_modules += {
  'name' : 'lua',
  'sources' : lua_sources,
  'dependencies' : [lua_dep, socket_libs],
  'plugin_dir' : 'lua',
  'enabled' : lua_dep.found() and get_option('lua').allowed(),
}

if lua_dep.found() and get_option('lua').allowed()
  if host_system == 'windows'
    # VLC looks for everything next to the executable on Windows
    luac_install_dir = prefix_path / 'lua'
    lua_pkgdata_install_dir = prefix_path / 'lua'
  else
    luac_install_dir = pkglibexecdir_path / 'lua'
    lua_pkgdata_install_dir = pkgdatadir_path / 'lua'
  endif

  luac = find_program('luac', required: true)

  lua_modules = files(
    '../../share/lua/extensions/VLSub.lua',
    '../../share/lua/intf/cli.lua',
    '../../share/lua/intf/dummy.lua',
    '../../share/lua/intf/dumpmeta.lua',
    '../../share/lua/intf/luac.lua',
    '../../share/lua/intf/modules/host.lua',
    '../../share/lua/intf/telnet.lua',
    '../../share/lua/meta/art/02_frenchtv.lua',
    '../../share/lua/meta/art/03_lastfm.lua',
    '../../share/lua/meta/art/01_googleimage.lua',
    '../../share/lua/meta/art/00_musicbrainz.lua',
    '../../share/lua/meta/reader/filename.lua',
    '../../share/lua/modules/common.lua',
    '../../share/lua/modules/dkjson.lua',
    '../../share/lua/modules/sandbox.lua',
    '../../share/lua/modules/simplexml.lua',
    '../../share/lua/playlist/anevia_streams.lua',
    '../../share/lua/playlist/anevia_xml.lua',
    '../../share/lua/playlist/bbc_co_uk.lua',
    '../../share/lua/playlist/cue.lua',
    '../../share/lua/playlist/dailymotion.lua',
    '../../share/lua/playlist/extreme.lua',
    '../../share/lua/playlist/france2.lua',
    '../../share/lua/playlist/jamendo.lua',
    '../../share/lua/playlist/katsomo.lua',
    '../../share/lua/playlist/koreus.lua',
    '../../share/lua/playlist/lelombrik.lua',
    '../../share/lua/playlist/newgrounds.lua',
    '../../share/lua/playlist/pinkbike.lua',
    '../../share/lua/playlist/rockbox_fm_presets.lua',
    '../../share/lua/playlist/soundcloud.lua',
    '../../share/lua/playlist/vimeo.lua',
    '../../share/lua/playlist/vocaroo.lua',
    '../../share/lua/playlist/twitch.lua',
    '../../share/lua/playlist/zapiks.lua',
    '../../share/lua/sd/fmc.lua',
    '../../share/lua/sd/jamendo.lua',
  )

  foreach m : lua_modules
    module_path = m.full_path().replace(vlc_src_root / 'share/lua/', '')
    build_name = module_path.replace('.lua', '').underscorify()
    splitpath = module_path.split('/')
    output = splitpath.get(splitpath.length() - 1).replace('.lua', '.luac')
    subdir = '/'.join(splitpath.slice(0, splitpath.length() - 1))
    custom_target(build_name,
                  input:   [m],
                  output:  [output],
                  build_by_default: true,
                  build_subdir: subdir,
                  install: true,
                  install_dir: luac_install_dir / subdir,
                  command: [luac, '-o', '@OUTPUT@', '@INPUT0@'])
  endforeach

  lua_pkgdata = files(
  )

  foreach m : lua_pkgdata
    splitpath = m.full_path().replace(vlc_src_root / 'share/lua/', '').split('/')
    subdir = '/'.join(splitpath.slice(0, splitpath.length() - 1))
    install_data(m, install_dir: lua_pkgdata_install_dir / subdir)
  endforeach

endif