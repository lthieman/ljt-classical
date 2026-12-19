/*****************************************************************************
 * HistoryCsv.cpp: reading the listening history back from the exported CSV
 *****************************************************************************
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation; either version 2.1 of the License, or
 * (at your option) any later version.
 *****************************************************************************/
#ifdef HAVE_CONFIG_H
# include "config.h"
#endif

#include "HistoryCsv.h"

#include <cstring>
#include <map>

using medialibrary::PlayEventAction;
using medialibrary::PlayEventImport;

namespace
{
/* RFC 4180: quoted fields may hold commas, quotes ("") and line breaks */
std::vector<std::vector<std::string>> splitRecords( const std::string& text )
{
    std::vector<std::vector<std::string>> records;
    std::vector<std::string> row;
    std::string field;
    bool quoted = false, any = false;
    auto endField = [&]() { row.push_back( std::move( field ) ); field.clear(); };
    auto endRecord = [&]()
    {
        endField();
        /* a blank line is not a record */
        if ( any || row.size() > 1 )
            records.push_back( std::move( row ) );
        row.clear();
        any = false;
    };
    for ( size_t i = 0; i < text.size(); ++i )
    {
        const char c = text[i];
        if ( quoted )
        {
            if ( c == '"' )
            {
                if ( i + 1 < text.size() && text[i + 1] == '"' )
                {
                    field += '"';
                    ++i;
                }
                else
                    quoted = false;
            }
            else
                field += c;
        }
        else if ( c == '"' )
        {
            quoted = true;
            any = true;
        }
        else if ( c == ',' )
        {
            endField();
            any = true;
        }
        else if ( c == '\r' )
        {
            if ( i + 1 < text.size() && text[i + 1] == '\n' )
                ++i;
            endRecord();
        }
        else if ( c == '\n' )
            endRecord();
        else
        {
            field += c;
            any = true;
        }
    }
    if ( any || !field.empty() || !row.empty() )
        endRecord();
    return records;
}

/* Whole non-negative number; false for anything else */
bool wholeNumber( const std::string& s, long long& out )
{
    if ( s.empty() || s.size() > 18 )
        return false;
    long long v = 0;
    for ( char c : s )
    {
        if ( c < '0' || c > '9' )
            return false;
        v = v * 10 + ( c - '0' );
    }
    out = v;
    return true;
}

/* "0.400" or "1" or "0,4": no locale involved */
bool fractionNumber( const std::string& s, float& out )
{
    if ( s.empty() )
        return false;
    double v = 0, scale = 0.1;
    bool dot = false, digit = false;
    for ( char c : s )
    {
        if ( c >= '0' && c <= '9' )
        {
            digit = true;
            if ( dot )
            {
                v += ( c - '0' ) * scale;
                scale /= 10;
            }
            else
                v = v * 10 + ( c - '0' );
        }
        else if ( ( c == '.' || c == ',' ) && !dot )
            dot = true;
        else
            return false;
    }
    out = static_cast<float>( v );
    return digit;
}

int indexOf( const char* const* names, size_t n, const std::string& s )
{
    for ( size_t i = 0; i < n; ++i )
        if ( s == names[i] )
            return static_cast<int>( i );
    return 0;
}

const char* const actions[] = { "", "finished", "skipped", "thumb_up", "thumb_down",
                                "another_version", "rated" };
const char* const weathers[] = { "", "clear", "cloudy", "fog", "rain", "snow", "storm" };
const char* const warmths[] = { "", "freezing", "cold", "mild", "warm", "hot" };
const char* const devices[] = { "", "desktop", "web_app" };
const char* const moods[] = { "", "calm", "cheerful", "wistful", "dramatic", "energetic", "focus" };
const char* const weekdays[] = { "Sunday", "Monday", "Tuesday", "Wednesday",
                                 "Thursday", "Friday", "Saturday" };
}

bool parseHistoryCsv( const std::string& input,
                      std::vector<PlayEventImport>& events, unsigned& skipped )
{
    skipped = 0;
    std::string text = input;
    if ( text.compare( 0, 3, "\xEF\xBB\xBF" ) == 0 )
        text.erase( 0, 3 );
    const auto records = splitRecords( text );
    if ( records.empty() )
        return false;

    std::map<std::string, size_t> col;
    for ( size_t i = 0; i < records[0].size(); ++i )
        col.emplace( records[0][i], i );
    if ( col.count( "unix_time" ) == 0 || col.count( "action" ) == 0 )
        return false;

    for ( size_t r = 1; r < records.size(); ++r )
    {
        const auto& rec = records[r];
        auto get = [&]( const char* name ) -> std::string
        {
            auto it = col.find( name );
            return it != col.end() && it->second < rec.size() ? rec[it->second] : std::string{};
        };
        PlayEventImport in;
        auto& e = in.event;
        long long ts = 0, n = 0;
        if ( !wholeNumber( get( "unix_time" ), ts ) || ts <= 0 )
        {
            ++skipped;
            continue;
        }
        e.timestamp = ts;
        const int action = indexOf( actions, 7, get( "action" ) );
        if ( action == 0 )
        {
            ++skipped;
            continue;
        }
        e.action = static_cast<PlayEventAction>( action );
        e.localHour = wholeNumber( get( "local_hour" ), n ) && n < 24 ? n : 0;
        e.month = wholeNumber( get( "month" ), n ) && n >= 1 && n <= 12 ? n : 1;
        /* an unknown weekday name is taken from the time instead */
        const std::string wd = get( "weekday" );
        int w = -1;
        for ( int i = 0; i < 7; ++i )
            if ( wd == weekdays[i] )
                w = i;
        e.weekday = w >= 0 ? w : static_cast<int>( ( ts / 86400 + 4 ) % 7 );
        float f = 1.f;
        if ( !fractionNumber( get( "fraction_heard" ), f ) )
            f = 1.f;
        e.fraction = f;
        e.weather = indexOf( weathers, 7, get( "weather" ) );
        e.warmth = indexOf( warmths, 6, get( "temperature" ) );
        e.device = indexOf( devices, 3, get( "device" ) );
        e.mood = indexOf( moods, 7, get( "mood" ) );
        e.workTitle = get( "work_title" );
        e.mediaTitle = get( "recording_title" );
        e.composer = get( "composer" );
        in.station = get( "station" );
        events.push_back( std::move( in ) );
    }
    return true;
}
