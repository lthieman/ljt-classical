/*****************************************************************************
 * RadioWeather.h: the weather, for the radio mode to learn from
 *****************************************************************************
 * LJT-Classical: the radio learns which music suits which circumstances.
 * The weather is one of them, and the only one that needs the network, so it
 * is off unless the user switches it on in the preferences.
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation; either version 2.1 of the License, or
 * (at your option) any later version.
 *****************************************************************************/

#ifndef RADIO_WEATHER_H
#define RADIO_WEATHER_H

#include <vlc_common.h>
#include <vlc_threads.h>

#include <cstdint>
#include <string>

class RadioWeather
{
public:
    explicit RadioWeather( vlc_object_t* obj );
    ~RadioWeather();
    RadioWeather( const RadioWeather& ) = delete;
    RadioWeather& operator=( const RadioWeather& ) = delete;

    /**
     * Looks the weather up in the background when the user asked for it
     * ("ml-radio-weather") and the last lookup is old. Cheap and safe to
     * call before every pick.
     */
    void refresh();
    /**
     * What the last lookup found, as medialibrary::RadioContext values; both
     * are 0 when the lookup is off, hasn't succeeded yet, or is too old.
     */
    void current( uint8_t& weather, uint8_t& warmth );

    /**
     * Reads the answer of the weather service (Open-Meteo "current" block).
     * @return false when the text isn't one
     */
    static bool parse( const char* json, uint8_t& weather, uint8_t& warmth );
    /// The address to ask, with the position rounded to a tenth of a degree
    /// (about 11 km): the service learns the area, not the street
    static std::string url( const std::string& base, double latitude, double longitude );

private:
    static void* run( void* data );
    void lookup( const std::string& address );

    vlc_object_t* m_obj;
    vlc_mutex_t m_lock;
    vlc_thread_t m_thread;
    bool m_running = false;
    bool m_joinable = false;
    vlc_tick_t m_lastTry = 0;
    vlc_tick_t m_lastGood = 0;
    uint8_t m_weather = 0;
    uint8_t m_warmth = 0;
    std::string m_address;
};

#endif
