/*****************************************************************************
 * RadioWeather.cpp: the weather, for the radio mode to learn from
 *****************************************************************************
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation; either version 2.1 of the License, or
 * (at your option) any later version.
 *****************************************************************************/

#ifdef HAVE_CONFIG_H
# include "config.h"
#endif

#include "RadioWeather.h"

#include <vlc_configuration.h>
#include <vlc_stream.h>
#include <vlc_tick.h>

#include <medialibrary/IRadio.h>

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace
{
/* Weather doesn't change fast: look again after half an hour, wait ten
 * minutes after a failure, and don't trust what is more than three hours old */
const vlc_tick_t RefreshEvery = VLC_TICK_FROM_SEC( 30 * 60 );
const vlc_tick_t RetryAfter = VLC_TICK_FROM_SEC( 10 * 60 );
const vlc_tick_t TooOld = VLC_TICK_FROM_SEC( 3 * 3600 );

/* strtod follows the locale, whose decimal separator may not be a point */
bool number( const char* p, double& out )
{
    bool negative = false;
    if ( *p == '-' )
    {
        negative = true;
        ++p;
    }
    if ( !isdigit( static_cast<unsigned char>( *p ) ) )
        return false;
    double v = 0;
    while ( isdigit( static_cast<unsigned char>( *p ) ) )
        v = v * 10 + ( *p++ - '0' );
    if ( *p == '.' )
    {
        ++p;
        double scale = 0.1;
        while ( isdigit( static_cast<unsigned char>( *p ) ) )
        {
            v += ( *p++ - '0' ) * scale;
            scale /= 10;
        }
    }
    out = negative ? -v : v;
    return true;
}

const char* find( const char* from, const char* key )
{
    auto p = strstr( from, key );
    return p == nullptr ? nullptr : p + strlen( key );
}
}

RadioWeather::RadioWeather( vlc_object_t* obj )
    : m_obj( obj )
{
    vlc_mutex_init( &m_lock );
}

RadioWeather::~RadioWeather()
{
    vlc_mutex_lock( &m_lock );
    const bool joinable = m_joinable;
    vlc_mutex_unlock( &m_lock );
    if ( joinable )
    {
        /* A lookup stuck on a bad connection mustn't hold up the shutdown */
        vlc_cancel( m_thread );
        vlc_join( m_thread, nullptr );
    }
}

std::string RadioWeather::url( const std::string& base, double latitude,
                               double longitude )
{
    /* Not printf's %f: it follows the locale */
    auto tenths = []( double degrees ) {
        const long t = std::lround( degrees * 10 );
        char buf[16];
        snprintf( buf, sizeof( buf ), "%s%ld.%ld", t < 0 ? "-" : "",
                  std::labs( t ) / 10, std::labs( t ) % 10 );
        return std::string( buf );
    };
    return base + "?latitude=" + tenths( latitude ) + "&longitude=" +
           tenths( longitude ) + "&current=temperature_2m,weather_code";
}

bool RadioWeather::parse( const char* json, uint8_t& weather, uint8_t& warmth )
{
    /* "current_units" comes first and has the same keys */
    auto current = find( json, "\"current\":{" );
    if ( current == nullptr )
        return false;
    auto t = find( current, "\"temperature_2m\":" );
    auto c = find( current, "\"weather_code\":" );
    double celsius, code;
    if ( t == nullptr || c == nullptr || !number( t, celsius ) || !number( c, code ) )
        return false;

    using Ctx = medialibrary::RadioContext;
    /* WMO weather interpretation codes */
    const int wmo = static_cast<int>( code );
    if ( wmo <= 1 )
        weather = Ctx::Clear;
    else if ( wmo <= 3 )
        weather = Ctx::Cloudy;
    else if ( wmo <= 48 )
        weather = Ctx::Fog;
    else if ( wmo <= 67 || ( wmo >= 80 && wmo <= 82 ) )
        weather = Ctx::Rain;
    else if ( wmo <= 77 || wmo == 85 || wmo == 86 )
        weather = Ctx::Snow;
    else if ( wmo >= 95 )
        weather = Ctx::Storm;
    else
        weather = Ctx::Cloudy;

    if ( celsius < 0 )
        warmth = Ctx::Freezing;
    else if ( celsius < 10 )
        warmth = Ctx::Cold;
    else if ( celsius < 20 )
        warmth = Ctx::Mild;
    else if ( celsius < 28 )
        warmth = Ctx::Warm;
    else
        warmth = Ctx::Hot;
    return true;
}

void RadioWeather::refresh()
{
    if ( !var_InheritBool( m_obj, "ml-radio-weather" ) )
        return;
    const auto now = vlc_tick_now();
    vlc_mutex_lock( &m_lock );
    const bool due = !m_running && ( m_lastTry == 0 || now - m_lastTry >=
            ( m_lastGood >= m_lastTry && m_lastGood != 0 ? RefreshEvery : RetryAfter ) );
    if ( !due )
    {
        vlc_mutex_unlock( &m_lock );
        return;
    }
    char* base = var_InheritString( m_obj, "ml-radio-weather-url" );
    const double latitude = var_InheritFloat( m_obj, "ml-radio-latitude" );
    const double longitude = var_InheritFloat( m_obj, "ml-radio-longitude" );
    m_address = RadioWeather::url( base != nullptr ? base : "", latitude, longitude );
    free( base );
    if ( m_joinable )
    {
        /* The previous lookup is over, m_running says so */
        vlc_join( m_thread, nullptr );
        m_joinable = false;
    }
    m_lastTry = now;
    m_running = true;
    if ( vlc_clone( &m_thread, &RadioWeather::run, this ) == 0 )
        m_joinable = true;
    else
        m_running = false;
    vlc_mutex_unlock( &m_lock );
}

void RadioWeather::current( uint8_t& weather, uint8_t& warmth )
{
    weather = warmth = 0;
    if ( !var_InheritBool( m_obj, "ml-radio-weather" ) )
        return;
    vlc_mutex_lock( &m_lock );
    if ( m_lastGood != 0 && vlc_tick_now() - m_lastGood < TooOld )
    {
        weather = m_weather;
        warmth = m_warmth;
    }
    vlc_mutex_unlock( &m_lock );
}

void* RadioWeather::run( void* data )
{
    auto self = static_cast<RadioWeather*>( data );
    std::string address;
    vlc_mutex_lock( &self->m_lock );
    address = self->m_address;
    vlc_mutex_unlock( &self->m_lock );
    self->lookup( address );
    vlc_mutex_lock( &self->m_lock );
    self->m_running = false;
    vlc_mutex_unlock( &self->m_lock );
    return nullptr;
}

namespace
{
/* Deletes the stream even when the thread is cancelled in the middle of a read */
struct StreamGuard
{
    stream_t* s;
    ~StreamGuard() { if ( s != nullptr ) vlc_stream_Delete( s ); }
};
}

void RadioWeather::lookup( const std::string& address )
{
    StreamGuard stream{ vlc_stream_NewURL( m_obj, address.c_str() ) };
    if ( stream.s == nullptr )
    {
        msg_Dbg( m_obj, "Weather lookup: can't open the service" );
        return;
    }
    char buf[4096];
    size_t len = 0;
    while ( len < sizeof( buf ) - 1 )
    {
        auto n = vlc_stream_Read( stream.s, buf + len, sizeof( buf ) - 1 - len );
        if ( n <= 0 )
            break;
        len += static_cast<size_t>( n );
    }
    buf[len] = '\0';
    uint8_t weather, warmth;
    if ( !parse( buf, weather, warmth ) )
    {
        msg_Dbg( m_obj, "Weather lookup: unexpected answer" );
        return;
    }
    vlc_mutex_lock( &m_lock );
    m_weather = weather;
    m_warmth = warmth;
    m_lastGood = vlc_tick_now();
    vlc_mutex_unlock( &m_lock );
    msg_Dbg( m_obj, "Weather: %d, warmth %d", weather, warmth );
}
