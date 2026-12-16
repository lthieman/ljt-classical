/*****************************************************************************
 * HistoryCsv.h: reading the listening history back from the exported CSV
 *****************************************************************************
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation; either version 2.1 of the License, or
 * (at your option) any later version.
 *****************************************************************************/
#ifndef VLC_ML_HISTORYCSV_H
#define VLC_ML_HISTORYCSV_H

#include <medialibrary/IRadio.h>

#include <string>
#include <vector>

/**
 * Reads the file written by the history export. The columns are found by the
 * names in the first line, so their order does not matter and unknown ones are
 * ignored. A line without a time or a known action is skipped and counted in
 * @a skipped. Returns false when the text has no usable header at all.
 */
bool parseHistoryCsv( const std::string& text,
                      std::vector<medialibrary::PlayEventImport>& events,
                      unsigned& skipped );

#endif
