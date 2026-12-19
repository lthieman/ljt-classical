/*****************************************************************************
 * simple_preferences.cpp : "Simple preferences"
 ****************************************************************************
 * Copyright (C) 2006-2010 the VideoLAN team
 *
 * Authors: Clément Stenac <zorglub@videolan.org>
 *          Antoine Cellerier <dionoea@videolan.org>
 *          Jean-Baptiste Kempf <jb@videolan.org>
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston MA 02110-1301, USA.
 *****************************************************************************/

#ifdef HAVE_CONFIG_H
# include "config.h"
#endif

#include "simple_preferences.hpp"
#include "preferences_widgets.hpp"
#include "dialogs/dialogs_provider.hpp"
#include "maininterface/mainctx.hpp"
#include "util/accessible_compat_attached.hpp"
#include "util/color_scheme_model.hpp"
#include "util/proxycolumnmodel.hpp"
#include "medialibrary/mlrecentmediamodel.hpp"

#include <vlc_config_cat.h>
#include <vlc_configuration.h>
#include <vlc_aout.h>

#include <QString>
#include <QFont>
#include <QToolButton>
#include <QButtonGroup>
#include <QSignalMapper>
#include <QVBoxLayout>
#include <QScrollArea>

#include <QStyleFactory>
#include <QScreen>
#include <QDir>

#include <QSpinBox>
#include <QCheckBox>
#include <QLabel>
#include <QPushButton>
#include <QGridLayout>
#include <QWidget>
#include <QHBoxLayout>
#include <QDialog>
#include <QFileDialog>
#include <QMessageBox>
#include <QDateTime>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QRegularExpression>

#include <cassert>
#include <math.h>
#ifdef _WIN32
#include <QOperatingSystemVersion>
#include <wrl/client.h>
#endif

#include <QRandomGenerator>
#include <QListWidget>
#include <QSignalBlocker>
#include <QCompleter>
#include <QGraphicsOpacityEffect>
#include <QFile>
#include <QHash>
#include <QLocale>
#include <memory>

#ifdef _WIN32
# include <winsock2.h>
# include <ws2tcpip.h>
#else
# include <ifaddrs.h>
# include <arpa/inet.h>
# include <net/if.h>
#endif

#define ICON_HEIGHT 48
#define ICON_WIDTH 48

#ifdef _WIN32
# include <vlc_charset.h>
# include <shobjidl.h>
#endif
#include <vlc_modules.h>
#include <vlc_interface.h>

static struct {
    const char iso[6];
    const char name[34];

} const language_map[] = {
    { "auto",  N_("Auto") },
    { "en",    "American English" },
    { "ar",    "عربي" },
    { "bn",    "বাংলা" },
    { "pt_BR", "Português Brasileiro" },
    { "en_GB", "British English" },
    { "el",    "Νέα Ελληνικά" },
    { "bg",    "български език" },
    { "ca",    "Català" },
    { "zh_TW", "正體中文" },
    { "cs",    "Čeština" },
    { "cy",    "Cymraeg" },
    { "da",    "Dansk" },
    { "nl",    "Nederlands" },
    { "fi",    "Suomi" },
    { "et",    "eesti keel" },
    { "eu",    "Euskara" },
    { "fr",    "Français" },
    { "ga",    "Gaeilge" },
    { "gd",    "Gàidhlig" },
    { "gl",    "Galego" },
    { "ka",    "ქართული" },
    { "de",    "Deutsch" },
    { "he",    "עברית" },
    { "hr",    "hrvatski" },
    { "hu",    "Magyar" },
    { "hy",    "հայերեն" },
    { "is",    "íslenska" },
    { "id",    "Bahasa Indonesia" },
    { "it",    "Italiano" },
    { "ja",    "日本語" },
    { "ko",    "한국어" },
    { "lt",    "lietuvių" },
    { "mn",    "Монгол хэл" },
    { "ms",    "Melayu" },
    { "nb",    "Bokmål" },
    { "nn",    "Nynorsk" },
    { "kk",    "Қазақ тілі" },
    { "km",    "ភាសាខ្មែរ" },
    { "ne",    "नेपाली" },
    { "oc",    "Occitan" },
    { "fa",    "فارسی" },
    { "pl",    "Polski" },
    { "pt_PT", "Português" },
    { "pa",    "ਪੰਜਾਬੀ" },
    { "ro",    "Română" },
    { "ru",    "Русский" },
    { "zh_CN", "简体中文" },
    { "si",    "සිංහල" },
    { "sr",    "српски" },
    { "sk",    "Slovensky" },
    { "sl",    "slovenščina" },
    { "ckb",   "کوردیی سۆرانی" },
    { "es",    "Español" },
    { "sv",    "Svenska" },
    { "te",    "తెలుగు" },
    { "tr",    "Türkçe" },
    { "uk",    "украї́нська мо́ва" },
    { "vi",    "tiếng Việt" },
    { "wa",    "Walon" }
};

static int getDefaultAudioVolume(const char *aout)
{
    if (!strcmp(aout, "") || !strcmp(aout, "any"))
#ifdef _WIN32
        /* All Windows aouts, that can be selected automatically, handle volume
         * saving. In case of automatic mode, we'll save the last volume for
         * every modules. Therefore, all volumes variable we be the same and we
         * can use the first one (mmdevice). */
        return config_GetFloat("mmdevice-volume") * 100.f + .5f;
#else
        return -1;
#endif

    /* Note: For hysterical raisins, this is sorted by decreasing priority
     * order (then alphabetical order). */
    if (!strcmp(aout, "pulse"))
        return -1;

#ifdef __linux__
    if (!strcmp(aout, "alsa") && module_exists("alsa"))
        return cbrtf(config_GetFloat("alsa-gain")) * 100.f + .5f;
#endif
#ifdef _WIN32
    if (!strcmp(aout, "mmdevice"))
        return config_GetFloat("mmdevice-volume") * 100.f + .5f;
#endif
#ifdef __APPLE__
    if (!strcmp(aout, "auhal") && module_exists("auhal"))
        return (config_GetFloat("auhal-volume") * 100.f + .5f)
                 / AOUT_VOLUME_DEFAULT;
#endif

    if (!strcmp(aout, "jack"))
        return cbrtf(config_GetFloat("jack-gain")) * 100.f + 0.5f;

#ifdef __OS2__
    if (!strcmp(aout, "kai"))
        return cbrtf(config_GetFloat("kai-gain")) * 100.f + .5f;
#endif
#ifdef _WIN32
    if (!strcmp(aout, "waveout"))
        return config_GetFloat("waveout-volume") * 100.f + .5f;
#endif

    return -1;
}

static const QString styleSettingsKey = QStringLiteral("MainWindow/QtStyle");

class PropertyResetter
{
public:
    PropertyResetter(QWidget *control, const char * property)
        : m_control {control}
        , m_property {property}
        , m_initialValue {m_control->property(property)}
    {
    }

    void reset()
    {
        bool success = m_control->setProperty(m_property.data(), m_initialValue);
        vlc_assert(success);
    }

private:
    QWidget *m_control;
    const QByteArray m_property;
    const QVariant m_initialValue;
};

/*********************************************************************
 * The List of categories
 *********************************************************************/
SPrefsCatList::SPrefsCatList( qt_intf_t *_p_intf, QWidget *_parent ) :
                                  QWidget( _parent ), p_intf( _p_intf )
{
    QHBoxLayout *layout = new QHBoxLayout();

    /* Use autoExclusive buttons and a mapper as QButtonGroup can't
       set focus (keys) when it manages the buttons's exclusivity.
       See QT bugs 131 & 816 and QAbstractButton's source code. */
    QSignalMapper *mapper = new QSignalMapper( layout );
    connect( mapper, &QSignalMapper::mappedInt, this, &SPrefsCatList::switchPanel );
    qreal dpr = devicePixelRatioF();

    auto addCategory = [&]( QString label, QString ltooltip, QString icon, int numb) {
        QToolButton * button = new QToolButton( this );
        /* Scale icon to non native size outside of toolbutton to avoid widget size */
        /* computation using native size */
        QPixmap scaled = QPixmap( icon )
              .scaledToHeight( ICON_HEIGHT * dpr, Qt::SmoothTransformation );
        scaled.setDevicePixelRatio( dpr );
        button->setIcon( scaled );
        button->setText( label );
        button->setToolTip( ltooltip );
        button->setToolButtonStyle( Qt::ToolButtonTextUnderIcon );
        button->setIconSize( QSize( ICON_WIDTH, ICON_HEIGHT ) );
        button->setMinimumWidth( 40 + ICON_WIDTH );
        button->setSizePolicy(QSizePolicy::MinimumExpanding, QSizePolicy::Minimum);
        button->setAutoRaise( true );
        button->setCheckable( true );
        button->setAutoExclusive( true );
        connect( button, &QToolButton::clicked, mapper, QOverload<>::of(&QSignalMapper::map) );
        mapper->setMapping( button, numb );
        layout->addWidget( button );
    };

    addCategory( qfut(INTF_TITLE), qfut(INTF_TOOLTIP), ":/prefsmenu/spref_interface.png" , SPrefsInterface );
    addCategory( qfut(AUDIO_TITLE), qfut(AUDIO_TOOLTIP), ":/prefsmenu/spref_audio.png", SPrefsAudio );
    addCategory( qfut(VIDEO_TITLE), qfut(VIDEO_TOOLTIP), ":/prefsmenu/spref_video.png", SPrefsVideo );
    addCategory( qfut(SUBPIC_TITLE), qfut(SUBPIC_TOOLTIP), ":/prefsmenu/spref_subtitles.png", SPrefsSubtitles );
    addCategory( qfut(INPUT_TITLE), qfut(INPUT_TOOLTIP), ":/prefsmenu/spref_input.png", SPrefsInputAndCodecs );
    addCategory( qfut(HOTKEYS_TITLE), qfut(HOTKEYS_TOOLTIP), ":/prefsmenu/spref_hotkeys.png", SPrefsHotkeys );
    if ( vlc_ml_instance_get( p_intf ) != nullptr )
        addCategory( qfut(ML_TITLE), qfut(ML_TOOLTIP), ":/prefsmenu/spref_medialibrary.png", SPrefsMediaLibrary );

    addCategory( qtr("Web"), qtr("Stream your library to a phone or browser"), ":/prefsmenu/spref_web.png", SPrefsWeb );
    addCategory( qtr("Radio"), qtr("How the radio learns what you like"), ":/prefsmenu/spref_radio.png", SPrefsRadio );

    qobject_cast<QToolButton*>(mapper->mapping(SPrefsInterface))->setChecked(true);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing( 1 );

    setSizePolicy(QSizePolicy::MinimumExpanding,QSizePolicy::Preferred);
    setMinimumWidth( ICON_HEIGHT * 6 + 10 );
    setLayout( layout );
}

void SPrefsCatList::switchPanel( int i )
{
    emit currentItemChanged( i );
}

/*********************************************************************
 * The Panels
 *********************************************************************/

template<typename ControlType, typename WidgetType>
void SPrefsPanel::configGeneric(const char* option, QLabel* label, WidgetType* control)
{
    module_config_t* p_config =  config_FindConfig( option );
    if( p_config )
    {
        auto configcontrol =  new ControlType(p_config, label, control );
        controls.append( configcontrol );
    }
    else
    {
        control->setEnabled( false );
        if( label )
            label->setEnabled( false );
    }
}

template<typename ControlType, typename WidgetType>
void SPrefsPanel::configGenericNoUi(const char* option, QLabel* label, WidgetType* control)
{
    module_config_t* p_config =  config_FindConfig( option );
    if( p_config )
    {
        auto configcontrol =  new ControlType(p_config, label, control );
        controls.append( configcontrol );
    }
    else
    {
        control->setVisible( false );
        if( label )
            label->setEnabled( false );
    }
}

template<typename ControlType>
void SPrefsPanel::configGenericFile(const char* option, QLabel* label, QLineEdit* control, QPushButton* button)
{
    module_config_t* p_config =  config_FindConfig( option );
    if( p_config )
    {
        auto configcontrol =  new ControlType(p_config, label, control, button );
        controls.append( configcontrol );
    }
    else
    {
        control->setEnabled( false );
        if( label )
            label->setEnabled( false );
        if( button )
            button->setEnabled( false );
    }
}

void SPrefsPanel::configBool(const char* option, QAbstractButton* control)
{
    module_config_t* p_config =  config_FindConfig( option );
    if( p_config )
    {
        auto configcontrol =  new BoolConfigControl(p_config, nullptr, control );
        controls.append( configcontrol );
    }
    else
    {
        control->setEnabled( false );
    }
}


/* IPv4 addresses of this computer, for the web server's "Listen on" list.
 * Returns {address, interface name}; the name is empty where unknown. */
static QList<QPair<QString, QString>> ListLocalAddresses()
{
    QList<QPair<QString, QString>> out;
#ifdef _WIN32
    SOCKET s = WSASocketW( AF_INET, SOCK_DGRAM, 0, nullptr, 0, 0 );
    if( s == INVALID_SOCKET )
        return out;
    INTERFACE_INFO info[32];
    DWORD bytes = 0;
    if( WSAIoctl( s, SIO_GET_INTERFACE_LIST, nullptr, 0, info, sizeof info,
                  &bytes, nullptr, nullptr ) == 0 )
    {
        for( DWORD i = 0; i < bytes / sizeof(INTERFACE_INFO); i++ )
        {
            if( !(info[i].iiFlags & IFF_UP) || (info[i].iiFlags & IFF_LOOPBACK) )
                continue;
            if( info[i].iiAddress.Address.sa_family != AF_INET )
                continue;
            char buf[INET_ADDRSTRLEN];
            inet_ntop( AF_INET, &info[i].iiAddress.AddressIn.sin_addr, buf, sizeof buf );
            out.append( { QString::fromLatin1( buf ), QString() } );
        }
    }
    closesocket( s );
#else
    struct ifaddrs *list = nullptr;
    if( getifaddrs( &list ) != 0 )
        return out;
    for( struct ifaddrs *a = list; a != nullptr; a = a->ifa_next )
    {
        if( a->ifa_addr == nullptr || a->ifa_addr->sa_family != AF_INET )
            continue;
        if( !(a->ifa_flags & IFF_UP) || (a->ifa_flags & IFF_LOOPBACK) )
            continue;
        char buf[INET_ADDRSTRLEN];
        inet_ntop( AF_INET, &((struct sockaddr_in *)a->ifa_addr)->sin_addr, buf, sizeof buf );
        out.append( { QString::fromLatin1( buf ), QString::fromLatin1( a->ifa_name ) } );
    }
    freeifaddrs( list );
#endif
    return out;
}

/* VPN-style interfaces: WireGuard/NetBird, Tailscale, tunnels, or the
 * 100.64.0.0/10 range those tools hand out. */
static bool LooksLikeVpn( const QString &addr, const QString &ifname )
{
    static const char *prefixes[] = { "wt", "wg", "tailscale", "tun", "zt", "utun", "nb-" };
    for( const char *p : prefixes )
        if( ifname.startsWith( QLatin1String( p ) ) )
            return true;
    const QStringList parts = addr.split( '.' );
    if( parts.size() == 4 && parts[0] == "100" )
    {
        int b = parts[1].toInt();
        return b >= 64 && b <= 127;
    }
    return false;
}

SPrefsPanel::SPrefsPanel( qt_intf_t *_p_intf, QWidget *_parent,
                          int _number ) : QWidget( _parent ), p_intf( _p_intf )
{
    module_config_t *p_config;
    ConfigControl *control;
    number = _number;
    lang = NULL;
    radioGroup = NULL;

    QVBoxLayout *panel_layout = new QVBoxLayout();
    QWidget *panel = new QWidget();
    panel_layout->setContentsMargins(3, 3, 3, 3);

    // Title Label
    QLabel *panel_label = new QLabel;
    QFont labelFont = QApplication::font();
    labelFont.setPointSize( labelFont.pointSize() + 6 );
    panel_label->setFont( labelFont );

    // Title <hr>
    QFrame *title_line = new QFrame;
    title_line->setFrameShape(QFrame::HLine);
    title_line->setFrameShadow(QFrame::Sunken);

    QFont italicFont = QApplication::font();
    italicFont.setItalic( true );

    switch( number )
    {
        /******************************
         * VIDEO Panel Implementation *
         ******************************/
        case SPrefsVideo:
        {
            auto& ui = m_videoUI;
            ui.setupUi( panel );
            panel_label->setText( qtr("Video Settings") );

            configBool( "video", ui.enableVideo );
            ui.videoZone->setEnabled( ui.enableVideo->isChecked() );
            connect( ui.enableVideo, &QCheckBox::toggled,
                     ui.videoZone, &QWidget::setEnabled );

            configBool( "fullscreen", ui.fullscreen );
            configBool( "video-deco", ui.windowDecorations );
            configGeneric<StringListConfigControl>("vout", ui.voutLabel, ui.outputModule);

            ui.fullscreenScreenBox->addItem( qtr("Automatic"), -1 );
            int i_screenCount = 0;
            foreach( QScreen* screen, QGuiApplication::screens() )
            {
                ui.fullscreenScreenBox->addItem( screen->name(), i_screenCount );
                i_screenCount++;
            }
            p_config = config_FindConfig( "qt-fullscreen-screennumber" );
            if( p_config )
            {
                int i_defaultScreen = p_config->value.i + 1;
                if ( i_defaultScreen < 0 || i_defaultScreen > ( ui.fullscreenScreenBox->count() - 1 ) )
                    ui.fullscreenScreenBox->setCurrentIndex( 0 );
                else
                    ui.fullscreenScreenBox->setCurrentIndex(p_config->value.i + 1);
            }

#ifdef _WIN32
            configBool( "directx-hw-yuv", ui.hwYUVBox );
#else
            ui.directXBox->setVisible( false );
#endif

#ifdef __OS2__
            configBool( "kva-fixt23", ui.kvaFixT23 );
            configGeneric<StringListConfigControl>( "kva-video-mode", ui.kvaVideoModeLabel,
                            ui.kvaVideoMode );
#else
            ui.kvaBox->setVisible( false );
#endif

            configGeneric<IntegerListConfigControl>( "deinterlace",  ui.deinterLabel, ui.deinterlaceBox );
            configGeneric<StringListConfigControl>( "deinterlace-mode", ui.deinterModeLabel, ui.deinterlaceModeBox );
            configGeneric<StringConfigControl>( "aspect-ratio", ui.arLabel, ui.arLine );

            configGenericFile<DirectoryConfigControl>( "snapshot-path",  ui.dirLabel,
                                 ui.snapshotsDirectory, ui.snapshotsDirectoryBrowse );
            configGeneric<StringConfigControl>( "snapshot-prefix", ui.prefixLabel, ui.snapshotsPrefix );
            configBool( "snapshot-sequential", ui.snapshotsSequentialNumbering );
            configGeneric<StringListConfigControl>( "snapshot-format", ui.arLabel, ui.snapshotsFormat );

            break;
        }

        /******************************
         * AUDIO Panel Implementation *
         ******************************/
        case SPrefsAudio:
        {
            auto& ui = m_audioUI;
            ui.setupUi( panel );
            panel_label->setText( qtr("Audio Settings") );

            configBool( "audio", ui.enableAudio );
            ui.audioZone->setEnabled( ui.enableAudio->isChecked() );
            connect( ui.enableAudio, &QCheckBox::toggled,
                     ui.audioZone, &QWidget::setEnabled );

            /* Build if necessary */
            QGridLayout * outputAudioLayout = qobject_cast<QGridLayout *>(ui.outputAudioBox->layout());

            auto audioControl = [this, outputAudioLayout](QString key, const char* property) {
                QLabel* label = new QLabel( qtr( "Device:" ) );
                label->setMinimumSize(QSize(250, 0));
                outputAudioLayout->addWidget( label, outputAudioLayout->rowCount(), 0, 1, 1 );

                QComboBox* device = new QComboBox;
                label->setBuddy( device );
                device->setSizePolicy( QSizePolicy::Ignored, QSizePolicy::Preferred  );
                outputAudioLayout->addWidget( device, outputAudioLayout->rowCount() - 1, 1, 1, -1 );

                audioControlGroups[key] = AudioControlGroup(label, device);
                configGenericNoUi<StringListConfigControl>(property, label, device);
            };

//audioControlFile is only used for oss
#if !defined(_WIN32) && !defined( __OS2__ )
            auto audioControlFile = [this, outputAudioLayout](QString key, const char* property) {
                QLabel* label = new QLabel( qtr( "Device:" ) );
                label->setMinimumSize(QSize(250, 0));
                outputAudioLayout->addWidget( label, outputAudioLayout->rowCount(), 0, 1, 1 );

                QHBoxLayout* hboxLayout = new QHBoxLayout;
                QLineEdit* device = new QLineEdit;
                label->setBuddy( device ); \
                hboxLayout->addWidget( device ); \
                QPushButton * browse = new QPushButton( qtr( "Browse..." ) );
                hboxLayout->addWidget( browse );
                outputAudioLayout->addLayout( hboxLayout, outputAudioLayout->rowCount() - 1, 1, 1, 1, Qt::AlignLeft );

                audioControlGroups[key] = AudioControlGroup(label, device, browse);
                configGenericFile<FileConfigControl>(property, label, device, browse);
            };
#endif

#ifdef _WIN32
            audioControl("directx", "directx-audio-device" );
            audioControl("waveout", "waveout-audio-device" );

#elif defined( __OS2__ )
            audioControl("kai", "kai-audio-device" );
#else
            if( module_exists( "alsa" ) )
                audioControl("alsa", "alsa-audio-device" );

            if( module_exists( "oss" ) )
                audioControlFile("oss", "oss-audio-device" );
#endif

#ifdef _WIN32
            audioControl("mmdevice", "mmdevice-audio-device" );

            configGeneric<IntegerListConfigControl>( "mmdevice-passthrough",
                                                     ui.mmdevicePassthroughLabel, ui.mmdevicePassthroughBox );
#else
            ui.mmdevicePassthroughLabel->setVisible( false );
            ui.mmdevicePassthroughBox->setVisible( false );
#endif

            int i_max_volume = config_GetInt( "qt-max-volume" );

            /* Audio Options */
            ui.volumeValue->setMaximum( i_max_volume );
            ui.defaultVolume->setMaximum( i_max_volume );

            connect( ui.defaultVolume, &QSlider::valueChanged,
                     this, &SPrefsPanel::updateAudioVolume );

            ui.defaultVolume_zone->setEnabled( ui.resetVolumeCheckbox->isChecked() );
            connect( ui.resetVolumeCheckbox, &QCheckBox::toggled,
                     ui.defaultVolume_zone, &QWidget::setEnabled );

            configGeneric<StringConfigControl>( "audio-language" , ui.langLabel, ui.preferredAudioLanguage );

            configBool( "spdif", ui.spdifBox );

            if( !module_exists( "normvol" ) )
                ui.volNormBox->setEnabled( false );
            else
            {
                configGeneric<FloatConfigControl>( "norm-max-level" , nullptr, ui.volNormSpin );
            }
            configGeneric<StringListConfigControl>( "audio-replay-gain-mode", ui.replayLabel,
                            ui.replayCombo );
            configGeneric<StringListConfigControl>( "audio-visual" , ui.visuLabel,
                            ui.visualisation);
            configBool( "audio-time-stretch", ui.autoscaleBox );

            /* Audio Output Specifics */
            configGeneric<StringListConfigControl>( "aout", ui.outputLabel, ui.outputModule );

            connect( ui.outputModule, QOverload<int>::of(&QComboBox::currentIndexChanged),
                     this, &SPrefsPanel::updateAudioOptions );

            /* File output exists on all platforms */
            configGenericFile<FileConfigControl>( "audiofile-file",  ui.fileLabel,
                                 ui.fileName, ui.fileBrowseButton );

            updateAudioOptions( ui.outputModule->currentIndex() );

            /* LastFM */
            if( module_exists( "audioscrobbler" ) )
            {
                configGeneric<StringConfigControl>( "lastfm-username", ui.lastfm_user_label,
                        ui.lastfm_user_edit );
                configGeneric<StringConfigControl>( "lastfm-password", ui.lastfm_pass_label,
                        ui.lastfm_pass_edit );

                if( config_ExistIntf( "audioscrobbler" ) )
                    ui.lastfm->setChecked( true );
                else
                    ui.lastfm->setChecked( false );

                ui.lastfm_zone->setVisible( ui.lastfm->isChecked() );

                connect( ui.lastfm, &QCheckBox::toggled, ui.lastfm_zone, &QWidget::setVisible );
                connect( ui.lastfm, &QtCheckboxChanged, this, &SPrefsPanel::lastfm_Changed );
            }
            else
            {
                ui.lastfm->hide();
                ui.lastfm_zone->hide();
            }

            /* Normalizer */
            connect( ui.volNormBox, &QCheckBox::toggled, ui.volNormSpin, &QDoubleSpinBox::setEnabled );

            char* psz = config_GetPsz( "audio-filter" );
            qs_filter = qfu( psz ).split( ':', Qt::SkipEmptyParts );

            free( psz );

            bool b_enabled = ( qs_filter.contains( "normvol" ) );
            ui.volNormBox->setChecked( b_enabled );
            ui.volNormSpin->setEnabled( b_enabled && ui.volNormBox->isEnabled() );

            /* Volume Label */
            updateAudioVolume( ui.defaultVolume->value() ); // First time init

            break;
        }

        /*****************************************
         * INPUT AND CODECS Panel Implementation *
         *****************************************/
        case SPrefsInputAndCodecs:
        {
            auto& ui = m_inputCodecUI;
            ui.setupUi( panel );
            panel_label->setText( qtr("Input & Codecs Settings") );

            /* Disk Devices */
            {
                ui.DVDDeviceComboBox->setToolTip(
                    qtr( "If this property is blank, different values\n"
                         "for DVD, VCD, and CDDA are set.\n"
                         "You can define a unique one or configure them \n"
                         "individually in the advanced preferences." ) );
                bool have_cdda = module_exists( "cdda" );
                char *dvd_discpath = config_GetPsz( "dvd" );
                char *vcd_discpath = config_GetPsz( "vcd" );
                char *cdda_discpath = have_cdda ? config_GetPsz( "cd-audio" ) : nullptr;
                if( dvd_discpath && vcd_discpath && ( !have_cdda || cdda_discpath ) )
                {
                    if( !strcmp( dvd_discpath, vcd_discpath ) &&
                        ( !have_cdda || !strcmp( cdda_discpath, dvd_discpath ) ) )
                    {
                        ui.DVDDeviceComboBox->setEditText( qfu( dvd_discpath ) );
                    }
                }
                free( cdda_discpath );
                free( dvd_discpath );
                free( vcd_discpath );
            }
#if !defined( _WIN32 ) && !defined( __OS2__)
            QStringList DVDDeviceComboBoxStringList = QStringList();
            DVDDeviceComboBoxStringList
                    << "dvd*" << "scd*" << "sr*" << "sg*" << "cd*";
            ui.DVDDeviceComboBox->addItems( QDir( "/dev/" )
                    .entryList( DVDDeviceComboBoxStringList, QDir::System )
                    .replaceInStrings( QRegularExpression(QStringLiteral("^")), "/dev/" )
            );
#endif
            configGeneric<StringConfigControl>( "dvd", ui.DVDLabel,
                            ui.DVDDeviceComboBox->lineEdit() );
            configGenericFile<DirectoryConfigControl>( "input-record-path",  ui.recordLabel,
                                 ui.recordPath, ui.recordBrowse );

            configGeneric<StringConfigControl>( "http-proxy", ui.httpProxyLabel, ui.proxy );
            configGeneric<IntegerConfigControl>( "postproc-q", ui.ppLabel, ui.PostProcLevel );
            configGeneric<IntegerListConfigControl>( "avi-index", ui.aviLabel, ui.AviRepair );

            /* live555 module prefs */
            configBool( "rtsp-tcp", ui.live555TransportRTSP_TCPRadio );
            if ( !module_exists( "live555" ) )
            {
                ui.live555TransportRTSP_TCPRadio->hide();
                ui.live555TransportHTTPRadio->hide();
                ui.live555TransportLabel->hide();
            }
            configGeneric<StringListConfigControl>( "dec-dev", ui.hwAccelLabel, ui.hwAccelModule );
            configBool( "input-fast-seek", ui.fastSeekBox );
            configGeneric<IntegerListConfigControl>( "avcodec-skiploopfilter", ui.filterLabel, ui.loopFilterBox );
            configGeneric<StringListConfigControl>( "sout-x264-tune", ui.x264Label, ui.tuneBox );
            configGeneric<StringListConfigControl>( "sout-x264-preset", ui.x264Label, ui.presetBox );
            configGeneric<StringListConfigControl>( "sout-x264-profile", ui.x264profileLabel, ui.profileBox );
            configGeneric<StringConfigControl>( "sout-x264-level", ui.x264profileLabel, ui.levelBox );
            configBool( "mkv-preload-local-dir", ui.mkvPreloadBox );

            /* Caching */
            /* Add the things to the ComboBox */
            ui.cachingCombo->addItem( qtr("Custom"), QVariant( CachingCustom ) );
            ui.cachingCombo->addItem( qtr("Lowest latency"), QVariant( CachingLowest ) );
            ui.cachingCombo->addItem( qtr("Low latency"), QVariant( CachingLow ) );
            ui.cachingCombo->addItem( qtr("Normal"), QVariant( CachingNormal ) );
            ui.cachingCombo->addItem( qtr("High latency"), QVariant( CachingHigh ) );
            ui.cachingCombo->addItem( qtr("Higher latency"), QVariant( CachingHigher ) );

#define TestCaC( name, factor ) \
    b_cache_equal =  b_cache_equal && \
     ( i_cache * factor == config_GetInt( name ) );
            /* Select the accurate value of the ComboBox */
            bool b_cache_equal = true;
            int i_cache = config_GetInt( "file-caching" );

            TestCaC( "network-caching", 10/3 );
            TestCaC( "disc-caching", 1);
            TestCaC( "live-caching", 1 );
            if( b_cache_equal )
                ui.cachingCombo->setCurrentIndex(
                    ui.cachingCombo->findData( QVariant( i_cache ) ) );
#undef TestCaC

            break;
        }

        /**********************************
         * INTERFACE Panel Implementation *
         **********************************/
        case SPrefsInterface:
        {
            auto& ui = m_interfaceUI;
            ui.setupUi( panel );
            panel_label->setText( qtr("Interface Settings") );

#ifndef _WIN32
            ui.langBox->hide();
#else
            for( size_t i = 0; i < ARRAY_SIZE( language_map ); i++)
                ui.langCombo->addItem( qfu( language_map[i].name ), language_map[i].iso );
            connect( ui.langCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &SPrefsPanel::langChanged );

            HKEY h_key;
            char *langReg = NULL;
            if( RegOpenKeyEx( HKEY_CURRENT_USER, TEXT("Software\\LJT-Classical\\"), 0, KEY_READ, &h_key )
                    == ERROR_SUCCESS )
            {
                WCHAR szData[256];
                DWORD len = 256;
                if( RegQueryValueEx( h_key, TEXT("Lang"), NULL, NULL, (LPBYTE) &szData, &len ) == ERROR_SUCCESS ) {
                    langReg = FromWide( szData );
                    ui.langCombo->setCurrentIndex( ui.langCombo->findData(qfu(langReg)) );
                }
            }
            free( langReg);
#endif

//            ui.defaultLabel->setFont( italicFont );
            ui.skinsLabel->setText(
                    qtr( "This is LJT-Classical's skinnable interface. You can download other skins at" )
                    + QString( " <a href=\"https://www.videolan.org/vlc/skins.php\">" )
                    + qtr( "VLC skins website" ) + QString( "</a>." ) );
            ui.skinsLabel->setFont( italicFont );

#ifdef _WIN32
            BUTTONACT( ui.assoButton, &SPrefsPanel::assoDialog );
#else
            ui.osGroupBox->hide();
#endif

            if( !module_exists( "skins2" ) )
            {
                ui.skins->hide();
                ui.skinImage->hide();
            }
            else
            {
                /* interface */
                char *psz_intf = config_GetPsz( "intf" );
                if( psz_intf )
                {
                    if( strstr( psz_intf, "skin" ) )
                        ui.skins->setChecked( true );
                }
                free( psz_intf );
            }

            {
                // Populate styles combobox:
                assert(qApp->property("initialStyle").isValid());
                const QString& initialStyle = qApp->property("initialStyle").toString();
                ui.stylesCombo->addItem( qtr( "System's default (%1)" ).arg( initialStyle ), initialStyle );
                const QStringList& styles = QStyleFactory::keys();
                for ( const auto& i : styles )
                {
#ifdef _WIN32
                    if( QOperatingSystemVersion::current() < QOperatingSystemVersion::Windows10 )
                    {
                        // Windows 11 style is broken on Windows < 10:
                        if( i == QLatin1String( "windows11" ) )
                            continue;
                    }
#endif
                    ui.stylesCombo->addItem( i, i );
                }
                const auto style = getSettings()->value( styleSettingsKey );

                if ( style.isValid() && style.canConvert<QString>() )
                    ui.stylesCombo->setCurrentText( style.toString() );
                ui.stylesCombo->insertSeparator( 1 );
                if ( ui.stylesCombo->currentIndex() < 0 )
                    ui.stylesCombo->setCurrentIndex( 0 ); /* default */
            }

            m_resetters.push_back( std::make_unique<PropertyResetter>( ui.stylesCombo, "currentIndex" ) );

            connect( ui.stylesCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
                     this, &SPrefsPanel::changeStyle );

            radioGroup = new QButtonGroup(this);
            radioGroup->addButton( ui.modernButton, 0 );
            radioGroup->addButton( ui.classicButton, 1 );
            radioGroup->addButton( ui.skins, 2 );

            configBool( "qt-minimal-view", ui.minimalviewBox );

            /*Update layout radio buttons based on the checkState of the following checkboxes*/
            connect(ui.menuBarCheck, &QtCheckboxChanged, this, &SPrefsPanel::updateLayoutSelection);
            connect(ui.pinVideoControlsCheckbox, &QtCheckboxChanged, this, &SPrefsPanel::updateLayoutSelection);
            connect(ui.titleBarCheckBox, &QtCheckboxChanged, this, &SPrefsPanel::updateLayoutSelection);

            /*Clicking on image will check the corresponding layout radio button*/
            layoutImages = new QButtonGroup( this );
            layoutImages->addButton( ui.modernImage, 0 );
            layoutImages->addButton( ui.classicImage, 1 );
            layoutImages->addButton( ui.skinImage, 2 );

            connect( layoutImages, qOverload<QAbstractButton*>( &QButtonGroup::buttonClicked ), this, &SPrefsPanel::imageLayoutClick );

            /* Set checkboxes depending on the layout selected*/
            connect(radioGroup, &QButtonGroup::idClicked, this, &SPrefsPanel::handleLayoutChange);
            connect(layoutImages, &QButtonGroup::idClicked, this, &SPrefsPanel::handleLayoutChange);

            configBool( "embedded-video", ui.embedVideo );
            configBool( "qt-video-autoresize", ui.resizingBox );
            connect( ui.embedVideo, &QCheckBox::toggled, ui.resizingBox, &QCheckBox::setEnabled );
            ui.resizingBox->setEnabled( ui.embedVideo->isChecked() );

            configBool( "qt-fs-controller", ui.fsController );
            configBool( "qt-system-tray", ui.systrayBox );
            configGeneric<IntegerListConfigControl>( "qt-notification", ui.notificationComboLabel,
                                                      ui.notificationCombo );
            connect( ui.systrayBox, &QCheckBox::toggled, [=]( bool checked ) {
                ui.notificationCombo->setEnabled( checked );
                ui.notificationComboLabel->setEnabled( checked );
            } );
            ui.notificationCombo->setEnabled( ui.systrayBox->isChecked() );

            configBool( "qt-pause-minimized", ui.pauseMinimizedBox );
            configBool( "playlist-tree", ui.treePlaylist );
            configBool( "play-and-pause", ui.playPauseBox );
            configGenericFile<FileConfigControl>( "skins2-last",  ui.skinFileLabel,
                                 ui.fileSkin, ui.skinBrowse );

            configBool( "metadata-network-access", ui.MetadataNetworkAccessMode );
            configBool( "qt-menubar", ui.menuBarCheck );


            configBool( "qt-pin-controls", ui.pinVideoControlsCheckbox );
            m_resetters.push_back(std::make_unique<PropertyResetter>(ui.pinVideoControlsCheckbox, "checked"));
            QObject::connect( ui.pinVideoControlsCheckbox, &QtCheckboxChanged, p_intf->p_mi, &MainCtx::setPinVideoControls );

            ui.colorSchemeComboBox->setModel( p_intf->p_mi->getColorScheme() );
            ui.colorSchemeComboBox->setCurrentText( p_intf->p_mi->getColorScheme()->currentText() );
            m_resetters.push_back(std::make_unique<PropertyResetter>( ui.colorSchemeComboBox, "currentIndex" ));
            QObject::connect( ui.colorSchemeComboBox, QOverload<int>::of(&QComboBox::currentIndexChanged)
                              , p_intf->p_mi->getColorScheme(), &ColorSchemeModel::setCurrentIndex );

            const double intfScaleFloatFactor = 100;
            const auto updateIntfUserScaleFactorFromControls =
                    [this, slider = ui.intfScaleFactorSlider, spinBox = ui.intfScaleFactorSpinBox, intfScaleFloatFactor](const int value)
            {
                if (slider->value() != value)
                {
                    QSignalBlocker s( slider );
                    slider->setValue( value );
                }
                if (spinBox->value() != value)
                {
                    QSignalBlocker s( spinBox );
                    spinBox->setValue( value );
                }
                p_intf->p_mi->setIntfUserScaleFactor( value / intfScaleFloatFactor );
            };

            ui.intfScaleFactorSlider->setRange( p_intf->p_mi->getMinIntfUserScaleFactor() * intfScaleFloatFactor
                                                 , p_intf->p_mi->getMaxIntfUserScaleFactor() * intfScaleFloatFactor);
            ui.intfScaleFactorSpinBox->setRange( p_intf->p_mi->getMinIntfUserScaleFactor() * intfScaleFloatFactor
                                                 , p_intf->p_mi->getMaxIntfUserScaleFactor() * intfScaleFloatFactor);

            updateIntfUserScaleFactorFromControls( p_intf->p_mi->getIntfUserScaleFactor() * intfScaleFloatFactor );
            m_resetters.push_back( std::make_unique<PropertyResetter>( ui.intfScaleFactorSlider, "value" ) );

            QObject::connect( ui.intfScaleFactorSlider, QOverload<int>::of(&QSlider::valueChanged)
                              , p_intf->p_mi , updateIntfUserScaleFactorFromControls );
            QObject::connect( ui.intfScaleFactorSpinBox, QOverload<int>::of(&QSpinBox::valueChanged)
                              , p_intf->p_mi , updateIntfUserScaleFactorFromControls );

            DialogsProvider *provider = DialogsProvider::getInstance();

            QObject::connect( ui.toolbarEditor, &QAbstractButton::clicked, provider, &DialogsProvider::showToolbarEditorDialog);

            configBool( "qt-titlebar", ui.titleBarCheckBox );

            /* UPDATE options */
#ifdef UPDATE_CHECK
            configBool( "qt-updates-notif", ui.updatesBox );
            configGeneric<IntegerConfigControl>( "qt-updates-days", nullptr, ui.updatesDays );
            ui.updatesDays->setEnabled( ui.updatesBox->isChecked() );
            connect( ui.updatesBox, &QCheckBox::toggled,
                     ui.updatesDays, &QSpinBox::setEnabled );
#else
            ui.updatesBox->hide();
            ui.updatesDays->hide();
#endif
            /* ONE INSTANCE options */
#if !defined( _WIN32 ) && !defined(__APPLE__) && !defined(__OS2__)
            if( !module_exists( "dbus" ) )
            {
                ui.OneInterfaceMode->hide();
                ui.EnqueueOneInterfaceMode->hide();
                ui.oneInstanceFromFile->hide();
            }
            else
#endif
            {
                configBool( "one-instance", ui.OneInterfaceMode );
                configBool( "playlist-enqueue", ui.EnqueueOneInterfaceMode );
                ui.EnqueueOneInterfaceMode->setEnabled( ui.OneInterfaceMode->isChecked() );
                connect( ui.OneInterfaceMode, &QCheckBox::toggled,
                         ui.EnqueueOneInterfaceMode, &QCheckBox::setEnabled );
                configBool( "one-instance-when-started-from-file", ui.oneInstanceFromFile );
            }

            configGeneric<IntegerListConfigControl>( "qt-auto-raise", ui.autoRaiseLabel, ui.autoRaiseComboBox );

            /* RECENTLY PLAYED options */

            const auto hasMedialibrary = p_intf->p_mi->hasMediaLibrary();

            ui.continuePlaybackLabel->setVisible( hasMedialibrary );
            ui.continuePlaybackComboBox->setVisible( hasMedialibrary );
            ui.saveRecentlyPlayed->setVisible( hasMedialibrary );
            ui.clearRecent->setVisible( hasMedialibrary );
            ui.clearRecentSpacer->changeSize( 0, 0 );

            if ( hasMedialibrary )
            {
                configGeneric<IntegerListConfigControl>( "restore-playback-pos", ui.continuePlaybackLabel, ui.continuePlaybackComboBox );
                configBool( "save-recentplay", ui.saveRecentlyPlayed );

                ui.clearRecentSpacer->changeSize( 1, 1, QSizePolicy::Expanding, QSizePolicy::Minimum );
                MLRecentMediaModel *recentsModel = new MLRecentMediaModel( ui.clearRecent );
                recentsModel->setMl( p_intf->p_mi->getMediaLibrary() );
                connect( ui.clearRecent, &QPushButton::clicked, recentsModel, &MLRecentMediaModel::clearHistory );
            }

            break;
        }

        /**********************************
         * SUBTITLES Panel Implementation *
         **********************************/
        case SPrefsSubtitles:
        {
            auto& ui = m_subtitlesUI;
            ui.setupUi( panel );
            panel_label->setText( qtr("Subtitle & On Screen Display Settings") );

            configBool( "osd", ui.OSDBox);
            configBool( "video-title-show", ui.OSDTitleBox);
            configGeneric<IntegerListConfigControl>( "video-title-position",
                            ui.OSDTitlePosLabel, ui.OSDTitlePos );

            configBool( "spu", ui.spuActiveBox);
            ui.spuZone->setEnabled( ui.spuActiveBox->isChecked() );
            connect( ui.spuActiveBox, &QCheckBox::toggled, ui.spuZone, &QWidget::setEnabled );

            configGeneric<StringListConfigControl>( "subsdec-encoding", ui.encodLabel,
                            ui.encoding );
            configGeneric<StringConfigControl>( "sub-language", ui.subLangLabel,
                            ui.preferredLanguage );

            configGeneric<IntegerListConfigControl>( "freetype-rel-fontsize",
                            ui.fontSizeLabel, ui.fontSize );

            configGeneric<FontConfigControl>( "freetype-font", ui.fontLabel, ui.font );
            configGeneric<ColorConfigControl>( "freetype-color", ui.fontColorLabel, ui.fontColor );
            configGeneric<IntegerListConfigControl>( "freetype-outline-thickness",
                            ui.fontEffectLabel, ui.effect );
            configGeneric<ColorConfigControl>( "freetype-outline-color", ui.outlineColorLabel,
                            ui.outlineColor );

            configGeneric<IntegerConfigControl>( "sub-margin", ui.subsPosLabel, ui.subsPosition );

            if( module_exists( "freetype" ) )
            {
                ui.shadowCheck->setChecked( config_GetInt( "freetype-shadow-opacity" ) > 0 );
                ui.backgroundCheck->setChecked( config_GetInt( "freetype-background-opacity" ) > 0 );
            }
            else
            {
                ui.shadowCheck->setEnabled( false );
                ui.backgroundCheck->setEnabled( false );
            }

            configGeneric<IntegerListConfigControl>( "secondary-sub-alignment",
                            ui.secondarySubsAlignmentLabel, ui.secondarySubsAlignment );
            configGeneric<IntegerConfigControl>( "secondary-sub-margin", ui.secondarySubsPosLabel, ui.secondarySubsPosition );
            break;
        }

        /********************************
         * HOTKEYS Panel Implementation *
         ********************************/
        case SPrefsHotkeys:
        {
            QGridLayout *gLayout = new QGridLayout;
            panel->setLayout( gLayout );
            int line = 0;

            panel_label->setText( qtr( "Configure Hotkeys" ) );
            control = new KeySelectorControl( this );
            control->insertInto( gLayout, line );
            controls.append( control );

            line++;

            p_config = config_FindConfig( "hotkeys-y-wheel-mode" );
            control = new IntegerListConfigControl( p_config, this );
            control->insertInto( gLayout, line );
            controls.append( control );

            line++;

            p_config = config_FindConfig( "hotkeys-x-wheel-mode" );
            control = new IntegerListConfigControl( p_config, this );
            control->insertInto( gLayout, line );
            controls.append( control );

#ifdef _WIN32
            line++;

            p_config = config_FindConfig( "qt-disable-volume-keys" );
            control = new BoolConfigControl( p_config, this );
            control->insertInto( gLayout, line );
            controls.append( control );
#endif
            break;
        }

        /**************************************
         * WEB SERVER Panel Implementation    *
         **************************************/
        /**************************************
         * RADIO Panel Implementation          *
         **************************************/
        case SPrefsRadio:
        {
            auto& ui = m_radioUI;
            ui.setupUi( panel );
            panel_label->setText( qtr("Radio Settings") );

            struct IntRow { const char* option; QLabel* label; QSpinBox* spin; int lo, hi; };
            struct FloatRow { const char* option; QLabel* label; QDoubleSpinBox* spin; double lo, hi; };
            const std::vector<IntRow> ints = {
                { "ml-radio-early-skip", ui.earlySkipLabel, ui.earlySkipSpin, 0, 100 },
                { "ml-radio-finished", ui.finishedLabel, ui.finishedSpin, 0, 100 },
                { "ml-radio-repeat-hours", ui.repeatHoursLabel, ui.repeatHoursSpin, 0, 8760 },
                { "ml-radio-repeat-works", ui.repeatWorksLabel, ui.repeatWorksSpin, 0, 100000 },
                { "ml-radio-context", ui.contextLabel, ui.contextSpin, 0, 100 },
            };
            const std::vector<FloatRow> floats = {
                { "ml-radio-thumb-up", ui.thumbUpLabel, ui.thumbUpSpin, -4, 4 },
                { "ml-radio-thumb-down", ui.thumbDownLabel, ui.thumbDownSpin, -4, 4 },
                { "ml-radio-early-skip-step", ui.earlySkipStepLabel, ui.earlySkipStepSpin, -4, 4 },
                { "ml-radio-mid-skip-step", ui.midSkipStepLabel, ui.midSkipStepSpin, -4, 4 },
                { "ml-radio-finished-step", ui.finishedStepLabel, ui.finishedStepSpin, -4, 4 },
                { "ml-radio-another-step", ui.anotherStepLabel, ui.anotherStepSpin, -4, 4 },
                { "ml-radio-novelty", ui.noveltyLabel, ui.noveltySpin, 0.1, 10 },
                { "ml-radio-same-composer", ui.sameComposerLabel, ui.sameComposerSpin, 0, 1 },
                { "ml-radio-latitude", ui.latitudeLabel, ui.latitudeSpin, -90, 90 },
                { "ml-radio-longitude", ui.longitudeLabel, ui.longitudeSpin, -180, 180 },
            };
            struct BoolRow { const char* option; QCheckBox* check; };
            const std::vector<BoolRow> bools = {
                { "ml-radio-ctx-time", ui.ctxTimeCheck },
                { "ml-radio-ctx-weekend", ui.ctxWeekendCheck },
                { "ml-radio-ctx-season", ui.ctxSeasonCheck },
                { "ml-radio-ctx-weather", ui.ctxWeatherCheck },
                { "ml-radio-ctx-device", ui.ctxDeviceCheck },
                { "ml-radio-ctx-mood", ui.ctxMoodCheck },
                { "ml-radio-ctx-daylight", ui.ctxDaylightCheck },
                { "ml-radio-ctx-church", ui.ctxChurchCheck },
                { "ml-radio-ctx-holiday", ui.ctxHolidayCheck },
                { "ml-radio-southern", ui.southernCheck },
                { "ml-radio-weather", ui.weatherCheck },
            };
            for( const auto& r : bools )
                configBool( r.option, r.check );
            /* the position only matters when the weather is looked up */
            auto showPosition = [&ui]( bool on ) {
                /* the style does not grey disabled fields clearly, so fade them as well */
                const std::vector<QWidget*> parts = {
                    ui.cityLabel, ui.cityEdit, ui.latitudeLabel, ui.latitudeSpin,
                    ui.longitudeLabel, ui.longitudeSpin };
                for( QWidget* w : parts )
                {
                    w->setEnabled( on );
                    if( on )
                        w->setGraphicsEffect( nullptr );
                    else
                    {
                        auto* fade = new QGraphicsOpacityEffect( w );
                        fade->setOpacity( 0.4 );
                        w->setGraphicsEffect( fade );
                    }
                }
            };
            /* the position serves the weather lookup and the daylight */
            auto positionNeeded = [&ui, showPosition]() {
                showPosition( ui.weatherCheck->isChecked() || ui.ctxDaylightCheck->isChecked() );
            };
            connect( ui.weatherCheck, &QAbstractButton::toggled, this, positionNeeded );
            connect( ui.ctxDaylightCheck, &QAbstractButton::toggled, this, positionNeeded );
            positionNeeded();
            /* the city picker: a list inside the program (data/cities.tsv, from
             * GeoNames), searched as you type; choosing a city fills in the position */
            {
                struct City { double lat, lon; };
                auto cities = std::make_shared<QHash<QString, City>>();
                QStringList names;
                QFile file( QStringLiteral( ":/data/cities.tsv" ) );
                if( file.open( QIODevice::ReadOnly ) )
                {
                    QHash<QString, QString> countries;
                    const QByteArray all = file.readAll();
                    for( const QByteArray& line : all.split( '\n' ) )
                    {
                        const QList<QByteArray> f = line.split( '\t' );
                        if( f.size() < 6 )
                            continue;
                        const QString code = QString::fromLatin1( f[2] );
                        auto it = countries.find( code );
                        if( it == countries.end() )
                        {
                            QString cn = QLocale::territoryToString( QLocale::codeToTerritory( code ) );
                            it = countries.insert( code, cn.isEmpty() ? code : cn );
                        }
                        const QString where = ( f[3].isEmpty() ? QString() : QString::fromLatin1( f[3] ) + ", " ) + *it;
                        const City c = { f[4].toDouble(), f[5].toDouble() };
                        const QString name = QString::fromUtf8( f[0] ) + ", " + where;
                        if( !cities->contains( name ) )
                            names << name;
                        cities->insert( name, c );
                        if( !f[1].isEmpty() ) /* also findable by the plain spelling */
                        {
                            const QString plain = QString::fromUtf8( f[1] ) + ", " + where;
                            if( !cities->contains( plain ) )
                                names << plain;
                            cities->insert( plain, c );
                        }
                    }
                }
                if( names.isEmpty() )
                {
                    ui.cityLabel->hide();
                    ui.cityEdit->hide();
                }
                else
                {
                    auto* completer = new QCompleter( names, ui.cityEdit );
                    completer->setCaseSensitivity( Qt::CaseInsensitive );
                    completer->setFilterMode( Qt::MatchContains );
                    completer->setMaxVisibleItems( 12 );
                    ui.cityEdit->setCompleter( completer );
                    connect( completer, QOverload<const QString&>::of( &QCompleter::activated ), this,
                             [cities, &ui]( const QString& text ) {
                        auto it = cities->constFind( text );
                        if( it == cities->constEnd() )
                            return;
                        ui.latitudeSpin->setValue( it->lat );
                        ui.longitudeSpin->setValue( it->lon );
                    } );
                }
            }
            configGeneric<StringListConfigControl>( "ml-radio-country", ui.countryLabel, ui.countryCombo );
            configGeneric<IntegerListConfigControl>( "ml-radio-momentum", ui.momentumLabel, ui.momentumCombo );
            for( const auto& r : ints )
            {
                configGeneric<IntegerConfigControl>( r.option, r.label, r.spin );
                r.spin->setRange( r.lo, r.hi );
            }
            for( const auto& r : floats )
            {
                configGeneric<FloatConfigControl>( r.option, r.label, r.spin );
                r.spin->setRange( r.lo, r.hi );
            }
            /* the saved value is read again after the range is set */
            for( const auto& r : ints )
                if( module_config_t* c = config_FindConfig( r.option ) )
                    r.spin->setValue( config_GetInt( c->psz_name ) );
            for( const auto& r : floats )
                if( module_config_t* c = config_FindConfig( r.option ) )
                    r.spin->setValue( config_GetFloat( c->psz_name ) );
            positionNeeded();

            connect( ui.exportButton, &QPushButton::clicked, this, [this]() {
                vlc_medialibrary_t* ml = vlc_ml_instance_get( p_intf );
                if( ml == nullptr )
                {
                    QMessageBox::warning( this, qtr( "Export the history" ),
                        qtr( "The media library is not running, so there is no history to export." ) );
                    return;
                }
                const QString suggested = QDir::homePath() + "/radio-history-" +
                    QDate::currentDate().toString( Qt::ISODate ) + ".csv";
                const QString path = QFileDialog::getSaveFileName( this,
                    qtr( "Export the history" ), suggested,
                    qtr( "Spreadsheet file (*.csv);;All files (*)" ) );
                if( path.isEmpty() )
                    return;
                if( vlc_ml_export_play_history( ml, path.toUtf8().constData() ) == VLC_SUCCESS )
                    QMessageBox::information( this, qtr( "Export the history" ),
                        qtr( "The history was saved to %1." ).arg( path ) );
                else
                    QMessageBox::warning( this, qtr( "Export the history" ),
                        qtr( "The history could not be saved to %1." ).arg( path ) );
            } );
            connect( ui.importButton, &QPushButton::clicked, this, [this]() {
                vlc_medialibrary_t* ml = vlc_ml_instance_get( p_intf );
                if( ml == nullptr )
                {
                    QMessageBox::warning( this, qtr( "Import a history" ),
                        qtr( "The media library is not running, so a history cannot be imported." ) );
                    return;
                }
                const QString path = QFileDialog::getOpenFileName( this,
                    qtr( "Import a history" ), QDir::homePath(),
                    qtr( "Spreadsheet file (*.csv);;All files (*)" ) );
                if( path.isEmpty() )
                    return;
                vlc_ml_import_result_t res = {};
                if( vlc_ml_import_play_history( ml, path.toUtf8().constData(), &res ) != VLC_SUCCESS )
                {
                    QMessageBox::warning( this, qtr( "Import a history" ),
                        qtr( "%1 is not a history file that can be read." ).arg( path ) );
                    return;
                }
                QString text = qtr( "%1 events were added (%2 of them matched to pieces in this library), "
                                    "%3 were already in the history." )
                    .arg( res.i_added ).arg( res.i_linked ).arg( res.i_duplicates );
                if( res.i_rejected > 0 )
                    text += "\n" + qtr( "%1 lines could not be used." ).arg( res.i_rejected );
                QMessageBox::information( this, qtr( "Import a history" ), text );
            } );
            connect( ui.defaultsButton, &QPushButton::clicked, this, [ints, floats, bools]() {
                for( const auto& r : bools )
                    if( module_config_t* c = config_FindConfig( r.option ) )
                        r.check->setChecked( c->orig.i != 0 );
                for( const auto& r : ints )
                    if( module_config_t* c = config_FindConfig( r.option ) )
                        r.spin->setValue( c->orig.i );
                for( const auto& r : floats )
                    if( module_config_t* c = config_FindConfig( r.option ) )
                        r.spin->setValue( c->orig.f );
            } );
            break;
        }

        case SPrefsWeb:
        {
            auto& ui = m_webUI;
            ui.setupUi( panel );
            panel_label->setText( qtr("Web Server Settings") );

            configBool( "ljtweb-enable", ui.enableCheckBox );
            configBool( "ljtweb-playlists", ui.playlistsCheckBox );
            configGeneric<IntegerConfigControl>( "ljtweb-port", ui.portLabel, ui.portSpinBox );
            ui.portSpinBox->setRange( 1, 65535 );
            configGeneric<StringConfigControl>( "ljtweb-password", ui.passwordLabel, ui.passwordLineEdit );

            /* Listen-on list: tick any number of addresses. The setting is the
             * comma-separated list of the ticked ones. */
            char *curHost = config_GetPsz( "ljtweb-host" );
            const QStringList current = QString( curHost ? curHost : "127.0.0.1" )
                .split( QRegularExpression( "[,\\s]+" ), Qt::SkipEmptyParts );
            free( curHost );

            auto addHost = [&ui, &current]( const QString &text, const QString &addr ) {
                auto *item = new QListWidgetItem( text, ui.hostList );
                item->setData( Qt::UserRole, addr );
                item->setFlags( item->flags() | Qt::ItemIsUserCheckable );
                item->setCheckState( current.contains( addr ) ? Qt::Checked : Qt::Unchecked );
            };

            QString vpnAddr;
            QStringList known( { "127.0.0.1", "0.0.0.0" } );
            addHost( qtr("This computer (127.0.0.1)"), "127.0.0.1" );
            for( const auto &a : ListLocalAddresses() )
            {
                const bool vpn = LooksLikeVpn( a.first, a.second );
                QString text = a.first;
                if( vpn )
                {
                    text += qtr(" (VPN, recommended)");
                    if( vpnAddr.isEmpty() )
                        vpnAddr = a.first;
                }
                else if( !a.second.isEmpty() )
                    text += QString(" (%1)").arg( a.second );
                addHost( text, a.first );
                known << a.first;
            }
            addHost( qtr("All networks (0.0.0.0, less secure)"), "0.0.0.0" );
            for( const QString &c : current )
                if( !known.contains( c ) )
                {
                    /* an address that is not present right now: keep it in the list */
                    addHost( c, c );
                    known << c;
                }
            /* While the server is still off and listens on the default (this
             * computer), start with the VPN address ticked too, where there is
             * one. It is shown in the list and can be unticked. */
            if( !vpnAddr.isEmpty() && current == QStringList( "127.0.0.1" ) && !config_GetInt( "ljtweb-enable" ) )
                for( int i = 0; i < ui.hostList->count(); i++ )
                    if( ui.hostList->item( i )->data( Qt::UserRole ).toString() == vpnAddr )
                        ui.hostList->item( i )->setCheckState( Qt::Checked );
            ui.hostList->setFixedHeight( ui.hostList->sizeHintForRow( 0 ) * ui.hostList->count()
                                         + 2 * ui.hostList->frameWidth() + 4 );

            /* The ticked addresses; "all networks" covers the others, so it
             * is exclusive. */
            auto checkedHosts = [&ui]() {
                QStringList out;
                for( int i = 0; i < ui.hostList->count(); i++ )
                    if( ui.hostList->item( i )->checkState() == Qt::Checked )
                        out << ui.hostList->item( i )->data( Qt::UserRole ).toString();
                return out;
            };

            connect( ui.hostList, &QListWidget::itemChanged, this,
                [&ui]( QListWidgetItem *changed ) {
                    if( changed->checkState() != Qt::Checked )
                        return;
                    const bool all = changed->data( Qt::UserRole ).toString() == "0.0.0.0";
                    QSignalBlocker block( ui.hostList );
                    for( int i = 0; i < ui.hostList->count(); i++ )
                    {
                        QListWidgetItem *it = ui.hostList->item( i );
                        const bool itAll = it->data( Qt::UserRole ).toString() == "0.0.0.0";
                        if( it != changed && ( all || itAll ) )
                            it->setCheckState( Qt::Unchecked );
                    }
                } );

            /* The server keeps only a hash of the password (it converts a typed one and
             * removes it from the settings), so the field is empty once one is set. */
            auto passwordIsSet = []() {
                char *h = config_GetPsz( "ljtweb-password-hash" );
                const bool set = h != nullptr && h[0] != '\0';
                free( h );
                return set;
            };
            auto showPasswordState = [&ui, passwordIsSet]() {
                ui.passwordLineEdit->setPlaceholderText( passwordIsSet()
                    ? qtr("A password is set. Type a new one to change it.") : QString() );
            };
            showPasswordState();

            auto refresh = [&ui, checkedHosts, passwordIsSet]() {
                const QStringList hosts = checkedHosts();
                /* the buttons start the server whatever the checkbox says, so the
                 * settings are always editable and always checked */
                const bool on = true;

                QStringList urls;
                for( const QString &h : hosts )
                {
                    if( h == "127.0.0.1" )
                        continue;
                    const QString shown = h == "0.0.0.0" ? QString( "this-computers-address" ) : h;
                    urls << QString( "http://%1:%2/" ).arg( shown ).arg( ui.portSpinBox->value() ).toHtmlEscaped();
                }
                ui.addressLabel->setText( on && !urls.isEmpty()
                    ? qtr("Open this on your phone: %1").arg( urls.join( qtr("  or  ") ) )
                    : QString() );

                QString warn;
                if( on && ui.passwordLineEdit->text().isEmpty() && !passwordIsSet() )
                    warn = qtr("Enter a password: the server will not start without one.");
                else if( on && hosts.isEmpty() )
                    warn = qtr("Tick at least one address to listen on.");
                else if( on && hosts.contains( "0.0.0.0" ) )
                    warn = qtr("Listening on all networks exposes the server to every network this computer is on. "
                               "Prefer your VPN address.");
                else if( on && hosts == QStringList( "127.0.0.1" ) )
                    warn = qtr("Only this computer can connect. Tick your VPN or local network address to use a phone.");
                ui.warningLabel->setText( warn );
            };
            connect( ui.enableCheckBox, &QCheckBox::toggled, this, refresh );
            connect( ui.hostList, &QListWidget::itemChanged, this, refresh );
            connect( ui.portSpinBox, QOverload<int>::of( &QSpinBox::valueChanged ), this, refresh );
            connect( ui.passwordLineEdit, &QLineEdit::textChanged, this, refresh );

            /* Start / restart / stop the running app's server without restarting the app. */
            auto serverStatus = [this, &ui]() {
                libvlc_int_t *libvlc = vlc_object_instance( p_intf );
                QString text;
                bool running = false;
                if( var_Type( libvlc, "ljtweb-status" ) != 0 )
                {
                    char *st = var_GetString( libvlc, "ljtweb-status" );
                    const QStringList f = QString::fromUtf8( st ? st : "" ).split( '|' );
                    free( st );
                    if( f.value( 0 ) == "running" )
                    {
                        running = true;
                        text = qtr("The web server is running on port %1, listening on %2.")
                                   .arg( f.value( 2 ), f.value( 1 ).replace( ',', ", " ) );
                    }
                    else if( f.value( 0 ) == "error" )
                        text = qtr("The web server could not start: %1.").arg( f.value( 1 ) );
                    else
                        text = qtr("The web server is not running.");
                }
                else
                    text = qtr("The web server is not running.");
                ui.statusLabel->setText( text );
                ui.startButton->setText( running ? qtr("Restart with these settings") : qtr("Start web server") );
                ui.stopButton->setEnabled( running );
            };
            connect( ui.startButton, &QPushButton::clicked, this,
                [this, &ui, serverStatus, checkedHosts, passwordIsSet, showPasswordState]() {
                    const bool noPassword = ui.passwordLineEdit->text().isEmpty() && !passwordIsSet();
                    if( noPassword || checkedHosts().isEmpty() )
                    {
                        ui.warningLabel->setText( noPassword
                            ? qtr("Enter a password: the server will not start without one.")
                            : qtr("Tick at least one address to listen on.") );
                        return;
                    }
                    apply();    /* the settings, so the server reads them */
                    libvlc_int_t *libvlc = vlc_object_instance( p_intf );
                    if( var_Type( libvlc, "ljtweb-control" ) == 0 )
                        intf_Create( libvlc, "ljtweb" );
                    else
                        var_SetString( libvlc, "ljtweb-control", "start" );
                    /* the server has now stored the password as a hash and removed
                     * the typed one: do not write it back when the dialog is saved */
                    if( passwordIsSet() )
                        ui.passwordLineEdit->clear();
                    showPasswordState();
                    serverStatus();
                } );
            connect( ui.stopButton, &QPushButton::clicked, this,
                [this, serverStatus]() {
                    var_SetString( vlc_object_instance( p_intf ), "ljtweb-control", "stop" );
                    serverStatus();
                } );
            serverStatus();

            connect( ui.showPasswordButton, &QPushButton::toggled, this,
                [&ui]( bool show ) {
                    ui.passwordLineEdit->setEchoMode( show ? QLineEdit::Normal : QLineEdit::Password );
                    ui.showPasswordButton->setText( show ? qtr("Hide") : qtr("Show") );
                } );
            connect( ui.generatePasswordButton, &QPushButton::clicked, this,
                [&ui]() {
                    static const char alphabet[] = "abcdefghijkmnpqrstuvwxyzABCDEFGHJKLMNPQRSTUVWXYZ23456789";
                    QString pw;
                    for( int i = 0; i < 16; i++ )
                        pw += QLatin1Char( alphabet[QRandomGenerator::system()->bounded( (int)sizeof(alphabet) - 1 )] );
                    ui.passwordLineEdit->setText( pw );
                    ui.showPasswordButton->setChecked( true );
                } );
            refresh();
        }
        break;

        /**************************************
         * MEDIA LIBRARY Panel Implementation *
         **************************************/
        case SPrefsMediaLibrary:
        {
            auto& ui = m_medialibUI;
            ui.setupUi( panel );
            panel_label->setText( qtr("Media Library Settings") );

            if ( vlc_ml_instance_get( p_intf ) != NULL )
            {
                AccessibleCompatAttached::setId( ui.mlGroupBox, "ml-groupbox" );
                auto foldersModel = new MLFoldersModel( this );
                foldersModel->setCtx( p_intf->p_mi );
                ui.entryPoints->setMLFoldersModel( foldersModel );
                mlFoldersEditor = ui.entryPoints;

                auto bannedFoldersModel = new MLBannedFoldersModel( this );
                bannedFoldersModel->setCtx( p_intf->p_mi );
                ui.bannedEntryPoints->setMLFoldersModel( bannedFoldersModel );
                mlBannedFoldersEditor = ui.bannedEntryPoints;

                BUTTONACT( ui.addButton, &SPrefsPanel::MLaddNewFolder );
                BUTTONACT( ui.banButton, &SPrefsPanel::MLBanFolder );

                connect( ui.reloadButton, &QPushButton::clicked
                        , p_intf->p_mi->getMediaLibrary(), &MediaLib::reload);
            }
            else
            {
                ui.mlGroupBox->hide( );
            }

            break;
        }
    }

    panel_layout->addWidget( panel_label );
    panel_layout->addWidget( title_line );

    QScrollArea *scroller= new QScrollArea;
    scroller->setWidget( panel );
    scroller->setWidgetResizable( true );
    scroller->setFrameStyle( QFrame::NoFrame );
    panel_layout->addWidget( scroller );

    setLayout( panel_layout );
}


void SPrefsPanel::updateAudioOptions( int number )
{

    auto setAudioDeviceVisible = [this](QString key, bool visible) {
        const AudioControlGroup& ctrl = audioControlGroups[key];
        if (ctrl.widget)
            ctrl.widget->setVisible( visible );
        if (ctrl.label)
            ctrl.label->setVisible( visible );
        if (ctrl.button)
            ctrl.button->setVisible( visible );
    };

    QString value = m_audioUI.outputModule->itemData( number ).toString();
#ifdef _WIN32
    /* Since MMDevice is most likely to be used by default, we show MMDevice
     * options by default */
    const bool mmDeviceEnabled = value == "mmdevice" || value == "any";
    m_audioUI.mmdevicePassthroughLabel->setVisible( mmDeviceEnabled );
    m_audioUI.mmdevicePassthroughBox->setVisible( mmDeviceEnabled );
    setAudioDeviceVisible("mmdevice", mmDeviceEnabled);

    setAudioDeviceVisible("waveout", value == "waveout");
#elif defined( __OS2__ )
    setAudioDeviceVisible("kai", value == "kai");
#else
    setAudioDeviceVisible("oss", value == "oss");
    setAudioDeviceVisible("alsa", value == "alsa");

#endif
    m_audioUI.fileControl->setVisible( ( value == "afile" ) );
    m_audioUI.spdifBox->setVisible( ( value == "alsa" || value == "oss" || value == "auhal" ||
                                             value == "waveout" ) );

    int volume = getDefaultAudioVolume(qtu(value));
    bool save = true;

    if (volume >= 0)
        save = config_GetInt("volume-save");

    m_audioUI.resetVolumeCheckbox->setChecked(!save);
    m_audioUI.resetVolumeCheckbox->setEnabled(volume >= 0);

    m_audioUI.defaultVolume->setValue((volume >= 0) ? volume : 100);
    m_audioUI.defaultVolume->setEnabled(volume >= 0);
}


SPrefsPanel::~SPrefsPanel()
{
    if (!m_isApplied)
        clean();

    qDeleteAll( controls ); controls.clear();
    free( lang );
}

/* Checks the layout radio button corresponding the image clicked */
void SPrefsPanel::imageLayoutClick( QAbstractButton* btn )
{
    QAbstractButton* layoutBtn = radioGroup->buttons().at( layoutImages->id( btn ) );
    assert( layoutBtn );
    layoutBtn->setChecked( true );
}

/* Change configurations depending on the layout selected and set check states of radioGroup */
void SPrefsPanel::handleLayoutChange( int id )
{
    auto ui = m_interfaceUI;
    if (id == 0) {
        // Modern layout selected
        ui.styleStackedWidget->setCurrentIndex(0);
        ui.menuBarCheck->setChecked(false);
        ui.titleBarCheckBox->setChecked(false);
        ui.pinVideoControlsCheckbox->setChecked(false);
    }
    else if (id == 1) {
        // Classic layout selected
        ui.styleStackedWidget->setCurrentIndex(0);
        ui.menuBarCheck->setChecked(true);
        ui.titleBarCheckBox->setChecked(true);
        ui.pinVideoControlsCheckbox->setChecked(true);
    }
    else if (id == 2) {
        ui.styleStackedWidget->setCurrentIndex(1);
    }
}

void SPrefsPanel::updateLayoutSelection()
{
    auto ui = m_interfaceUI;
    bool isModern = !ui.menuBarCheck->isChecked()
                    && !ui.titleBarCheckBox->isChecked()
                    && !ui.pinVideoControlsCheckbox->isChecked();

    ui.modernButton->setChecked(isModern);

    bool isClassic = ui.menuBarCheck->isChecked()
                     && ui.titleBarCheckBox->isChecked()
                     && ui.pinVideoControlsCheckbox->isChecked();

    ui.classicButton->setChecked(isClassic);

    if (!isModern && !isClassic) {
        radioGroup->setExclusive(false);
        ui.modernButton->setChecked(false);
        ui.classicButton->setChecked(false);
        radioGroup->setExclusive(true);
    }
}

void SPrefsPanel::updateAudioVolume( int volume )
{
    m_audioUI.volumeValue->setValue( volume );
}


/* Function called from the main Preferences dialog on each SPrefs Panel */
void SPrefsPanel::apply()
{
    m_isApplied = true;

    /* Generic save for ever panel */
    QList<ConfigControl *>::const_iterator i;
    for( i = controls.cbegin() ; i != controls.cend() ; ++i )
    {
        ConfigControl *c = qobject_cast<ConfigControl *>(*i);
        c->doApply();
    }

    switch( number )
    {
    case SPrefsInputAndCodecs:
    {
        /* Device default selection */
        QByteArray devicepath = m_inputCodecUI.DVDDeviceComboBox->currentText().toUtf8();
        if( devicepath.size() > 0 )
        {
            config_PutPsz( "dvd", devicepath.constData() );
            config_PutPsz( "vcd", devicepath.constData() );
            if( module_exists( "cdda" ) )
                config_PutPsz( "cd-audio", devicepath.constData() );
        }

#define CaC( name, factor ) config_PutInt( name, i_comboValue * factor )
        /* Caching */
        QComboBox *cachingCombo = m_inputCodecUI.cachingCombo;
        int i_comboValue = cachingCombo->itemData( cachingCombo->currentIndex() ).toInt();
        if( i_comboValue )
        {
            CaC( "file-caching", 1 );
            CaC( "network-caching", 10/3 );
            CaC( "disc-caching", 1 );
            CaC( "live-caching", 1 );
        }
        break;
#undef CaC
    }

    /* Interfaces */
    case SPrefsInterface:
    {
        if( m_interfaceUI.skins->isChecked() )
            config_PutPsz( "intf", "skins2,any" );
        else
        //if( m_interfaceUI.qt->isChecked() )
            config_PutPsz( "intf", "" );
#if !defined( _WIN32)
        if ( m_interfaceUI.stylesCombo->currentIndex() > 0 )
            getSettings()->setValue( styleSettingsKey, m_interfaceUI.stylesCombo->currentData().toString() );
        else
            getSettings()->remove( styleSettingsKey );
#endif

#ifdef _WIN32
    saveLang();
#endif
        break;
    }

    case SPrefsVideo:
    {
        int i_fullscreenScreen =   m_videoUI.fullscreenScreenBox->currentData().toInt();
        config_PutInt( "qt-fullscreen-screennumber", i_fullscreenScreen );
        break;
    }

    case SPrefsAudio:
    {
        bool b_checked = m_audioUI.volNormBox->isChecked();
        if( b_checked && !qs_filter.contains( "normvol" ) )
            qs_filter.append( "normvol" );
        if( !b_checked && qs_filter.contains( "normvol" ) )
            qs_filter.removeAll( "normvol" );

        config_PutPsz( "audio-filter", qtu( qs_filter.join( ":" ) ) );

        /* Default volume */
        int i_volume = m_audioUI.defaultVolume->value();
        bool b_reset_volume = m_audioUI.resetVolumeCheckbox->isChecked();
        char *psz_aout = config_GetPsz( "aout" );

        float f_gain = powf( i_volume / 100.f, 3 );

#define save_vol_aout( name ) \
            module_exists( name ) && ( !psz_aout || !strcmp( psz_aout, name ) || !strcmp( psz_aout, "any" ) )

        //FIXME this is moot
#if defined( _WIN32 )
        VLC_UNUSED( f_gain );
        if( save_vol_aout( "mmdevice" ) )
            config_PutFloat( "mmdevice-volume", i_volume / 100.f );
        if( save_vol_aout( "waveout" ) )
            config_PutFloat( "waveout-volume", i_volume / 100.f );
#elif defined( Q_OS_MAC )
        VLC_UNUSED( f_gain );
        if( save_vol_aout( "auhal" ) )
            config_PutFloat( "auhal-volume", i_volume / 100.f
                    * AOUT_VOLUME_DEFAULT );
#elif defined( __OS2__ )
        if( save_vol_aout( "kai" ) )
            config_PutFloat( "kai-gain",  f_gain );
#else
        if( save_vol_aout( "alsa" ) )
            config_PutFloat( "alsa-gain", f_gain );
        if( save_vol_aout( "jack" ) )
            config_PutFloat( "jack-gain", f_gain );
#endif
#undef save_vol_aout
        free( psz_aout );

        config_PutInt( "volume-save", !b_reset_volume );

        break;
    }
    case SPrefsSubtitles:
    {
        bool b_checked = m_subtitlesUI.shadowCheck->isChecked();
        if( b_checked && config_GetInt( "freetype-shadow-opacity" ) == 0 ) {
            config_PutInt( "freetype-shadow-opacity", 128 );
        }
        else if (!b_checked ) {
            config_PutInt( "freetype-shadow-opacity", 0 );
        }

        b_checked = m_subtitlesUI.backgroundCheck->isChecked();
        if( b_checked && config_GetInt( "freetype-background-opacity" ) == 0 ) {
            config_PutInt( "freetype-background-opacity", 128 );
        }
        else if (!b_checked ) {
            config_PutInt( "freetype-background-opacity", 0 );
        }
        break;
    }

    case SPrefsWeb:
    {
        QStringList hosts;
        for( int i = 0; i < m_webUI.hostList->count(); i++ )
            if( m_webUI.hostList->item( i )->checkState() == Qt::Checked )
                hosts << m_webUI.hostList->item( i )->data( Qt::UserRole ).toString();
        if( hosts.isEmpty() )
            hosts << "127.0.0.1";
        config_PutPsz( "ljtweb-host", hosts.join( ',' ).toUtf8().constData() );
        break;
    }

    case SPrefsMediaLibrary:
    {
        mlFoldersEditor->commit();
        mlBannedFoldersEditor->commit();
    }
    }
}

void SPrefsPanel::clean()
{
    for ( auto &resetter : m_resetters )
        resetter->reset();
}

void SPrefsPanel::lastfm_Changed( int i_state )
{
    if( i_state == Qt::Checked )
        config_AddIntf( "audioscrobbler" );
    else if( i_state == Qt::Unchecked )
        config_RemoveIntf( "audioscrobbler" );
}

void SPrefsPanel::changeStyle()
{
    const QString style = m_interfaceUI.stylesCombo->currentData().toString();

    QMetaObject::invokeMethod( qApp, [style]() {
        // Queue this call in order to prevent
        // updating the preferences dialog when
        // it is rejected:
        QApplication::setStyle( style );
    }, Qt::QueuedConnection );
}

void SPrefsPanel::langChanged( int i )
{
    free( lang );
    lang = strdup( language_map[i].iso );
}

void SPrefsPanel::configML()
{
#ifdef SQL_MEDIA_LIBRARY
    MLConfDialog *mld = new MLConfDialog( this, p_intf );
    mld->exec();
    delete mld;
#endif
}

#ifdef _WIN32
#include <QDialogButtonBox>
#include <QCoreApplication>
#include <QFileInfo>
#include <QDesktopServices>
#include <QUrl>
#include <string>
#include <shlobj.h>
#include "util/registry.hpp"

void SPrefsPanel::cleanLang() {
    QVLCRegistry qvReg( HKEY_CURRENT_USER );
    qvReg.DeleteValue( "Software\\LJT-Classical\\", "Lang" );
}

void SPrefsPanel::saveLang() {
    if( !lang ) return;

    if( !strncmp( lang, "auto", 4 ) ) {
        cleanLang();
    }
    else
    {
        QVLCRegistry qvReg( HKEY_CURRENT_USER );
        qvReg.WriteRegistry( "Software\\LJT-Classical\\", "Lang", lang );
    }
}

/* File associations.
 *
 * Windows 10 and 11 do not let a program make itself the default for a file
 * type: only the user can, in Settings. So this registers LJT-Classical as an
 * available application for the current user (no administrator rights, no
 * installer, and it works from any folder, including the portable one), then
 * opens Windows' own screen where the user picks what it should open. The
 * registry entries point at the running executable. */
static const wchar_t *const assoExtensions[] = {
    L".3ga", L".669", L".a52", L".aac", L".ac3", L".adt", L".adts", L".aif", L".aifc",
    L".aiff", L".au", L".amr", L".aob", L".ape", L".caf", L".cda", L".dts", L".flac",
    L".it", L".m4a", L".m4p", L".mid", L".mka", L".mlp", L".mod", L".mp1", L".mp2",
    L".mp3", L".mpc", L".mpga", L".oga", L".oma", L".opus", L".qcp", L".ra", L".rmi",
    L".snd", L".s3m", L".spx", L".tta", L".voc", L".vqf", L".w64", L".wav", L".wma",
    L".wv", L".xa", L".xm", L".3g2", L".3gp", L".3gp2", L".3gpp", L".amrec", L".amv",
    L".asf", L".avi", L".bik", L".divx", L".drc", L".dv", L".f4v", L".flv", L".gvi",
    L".gxf", L".m1v", L".m2t", L".m2v", L".m2ts", L".m4v", L".mkv", L".mov", L".mp2v",
    L".mp4", L".mp4v", L".mpa", L".mpe", L".mpeg", L".mpeg1", L".mpeg2", L".mpeg4",
    L".mpg", L".mpv2", L".mts", L".mtv", L".mxf", L".nsv", L".nuv", L".ogg", L".ogm",
    L".ogx", L".ogv", L".rec", L".rm", L".rmvb", L".rpl", L".thp", L".tod", L".ts",
    L".tts", L".vob", L".vro", L".webm", L".wmv", L".xesc", L".asx", L".b4s", L".cue",
    L".ifo", L".m3u", L".m3u8", L".pls", L".ram", L".sdp", L".vlc", L".wvx", L".xspf",
};

static void regSet( const std::wstring &key, const wchar_t *name, const std::wstring &value )
{
    RegSetKeyValueW( HKEY_CURRENT_USER, key.c_str(), name, REG_SZ, value.c_str(),
                     DWORD( ( value.size() + 1 ) * sizeof(wchar_t) ) );
}

static void registerApplication()
{
    const std::wstring exe = QDir::toNativeSeparators( QCoreApplication::applicationFilePath() ).toStdWString();
    const std::wstring command = L"\"" + exe + L"\" --started-from-file \"%1\"";
    const std::wstring classes = L"Software\\Classes\\";
    const std::wstring cap = L"Software\\LJT-Classical\\Capabilities";
    const std::wstring progId = L"LJTClassical.Media";

    /* How a file opened with LJT-Classical looks and what it runs */
    regSet( classes + progId, nullptr, L"LJT-Classical media file" );
    regSet( classes + progId + L"\\DefaultIcon", nullptr, exe + L",0" );
    regSet( classes + progId + L"\\shell\\open\\command", nullptr, command );

    /* Listed in "Open with" */
    const std::wstring app = classes + L"Applications\\" + QFileInfo( QString::fromStdWString( exe ) ).fileName().toStdWString();
    regSet( app, L"FriendlyAppName", L"LJT-Classical" );
    regSet( app + L"\\shell\\open\\command", nullptr, command );

    /* Offered in Settings > Default apps */
    regSet( cap, L"ApplicationName", L"LJT-Classical" );
    regSet( cap, L"ApplicationDescription", L"Classical music player based on VLC" );
    for( const wchar_t *ext : assoExtensions )
    {
        regSet( cap + L"\\FileAssociations", ext, progId );
        regSet( app + L"\\SupportedTypes", ext, L"" );
    }
    regSet( L"Software\\RegisteredApplications", L"LJT-Classical", cap );

    SHChangeNotify( SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr );
}

void SPrefsPanel::assoDialog()
{
    registerApplication();

    /* Windows 10 and 11: Settings > Default apps, opened on our own entry.
     * (The older association dialog only shows a message there telling the
     * user to find that screen themselves.) */
    if( QDesktopServices::openUrl( QUrl( QStringLiteral(
            "ms-settings:defaultapps?registeredAppUser=LJT-Classical" ) ) ) )
        return;

    /* Older Windows has no Settings app: use the classic dialog */
    if( SUCCEEDED( CoInitializeEx( NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE ) ) )
    {
        {
            Microsoft::WRL::ComPtr<IApplicationAssociationRegistrationUI> p_regui;
            if( SUCCEEDED( CoCreateInstance( __uuidof(ApplicationAssociationRegistrationUI),
                                             NULL, CLSCTX_INPROC_SERVER,
                                             IID_PPV_ARGS(&p_regui) ) ) )
                p_regui->LaunchAdvancedAssociationUI( L"LJT-Classical" );
        }
        CoUninitialize();
    }
}

#endif /* _WIN32 */

void SPrefsPanel::MLaddNewFolder() {
    const QUrl homeDirectory = QUrl::fromLocalFile(QDir::homePath());
    QUrl newEntryPoint = QFileDialog::getExistingDirectoryUrl( this
                                                              , qtr("Please choose an entry point folder")
                                                              , homeDirectory );

    if(! newEntryPoint.isEmpty() )
        mlFoldersEditor->add( newEntryPoint );
}

void SPrefsPanel::MLBanFolder( ) {
    const QUrl homeDirectory = QUrl::fromLocalFile(QDir::homePath());
    QUrl newEntryPoint = QFileDialog::getExistingDirectoryUrl( this
                                                              , qtr("Please choose an entry point folder")
                                                              , homeDirectory );

    if(! newEntryPoint.isEmpty() )
        mlBannedFoldersEditor->add( newEntryPoint );
}
