# The listening-history file

Preferences > Radio > History > **Export the history…** writes every event of the radio's
listening history to a plain CSV file. This page describes that file, so the data can be used in a
spreadsheet, a script or another program. **Import a history…** reads the same format back.

The history itself lives in the media library database (`ml.db` in
`~/.local/share/ljt-classical` on Linux), never in your music files.

## Format

- Comma separated, one event per line, **oldest first**, with a header line.
- UTF-8 text with a byte order mark at the start, so spreadsheet programs read accented names
  correctly. Most tools ignore or strip the mark; a script should open the file as `utf-8-sig`.
- Lines end with CR LF.
- A field is wrapped in double quotes only when it contains a comma, a double quote or a line
  break; a double quote inside is written twice (`""`), as in RFC 4180.
- Numbers use a dot and no thousands separator, whatever the language of the computer.
- A blank field means "unknown" or "none".

## Columns

| Column | Meaning |
|---|---|
| `time_utc` | When it happened, UTC, ISO 8601: `2026-12-16T21:14:05Z` |
| `unix_time` | The same moment in seconds since 1970-01-01 UTC |
| `local_hour` | Hour of the day on the listener's clock, 0 to 23 |
| `weekday` | Day of the week on the listener's clock: `Sunday` … `Saturday` |
| `month` | Month on the listener's clock, 1 to 12 |
| `action` | What happened, see below |
| `fraction_heard` | Share of the piece heard, 0.000 to 1.000 (meaning for `rated`: see below) |
| `station` | Name of the radio station that chose the piece; blank for a manual play or a deleted station |
| `composer` | The composer of the work as it is in the library now; blank if the work is gone |
| `work_title` | Title of the work when the event happened |
| `recording_title` | Title of the track or recording when the event happened |
| `weather` | `clear`, `cloudy`, `fog`, `rain`, `snow` or `storm`; blank unless the weather lookup was on |
| `temperature` | `freezing` (below 0 °C), `cold` (below 10), `mild` (below 20), `warm` (below 28) or `hot`; blank unless the weather lookup was on |
| `device` | Where it was played: `desktop` or `web_app` (the phone or browser app); blank if unknown |
| `mood` | The mood the listener had declared: `calm`, `cheerful`, `wistful`, `dramatic`, `energetic` or `focus`; blank for none. Files from before this column was added import without it |
| `event_id` | The event's number in the database |
| `station_id`, `work_id`, `media_id` | Database numbers of the station, work and recording; 0 when there is none |

The titles are copies made at the time of the event, so the history still reads sensibly if a file
is later renamed or removed. The three `*_id` columns and `event_id` mean something only inside the
library that wrote them: use the names and titles to compare files from different libraries.

## Actions

| `action` | Meaning |
|---|---|
| `finished` | The piece played to the end (or past the "counts as heard" point) |
| `skipped` | The listener moved on; `fraction_heard` says how far they got |
| `thumb_up` | The listener liked the piece |
| `thumb_down` | The listener disliked the piece |
| `another_version` | The listener asked for a different recording of the same work |
| `rated` | A star rating was set by hand. Here `fraction_heard` is **the number of stars divided by five** (0.800 is four stars, 0.000 means the rating was cleared) |

## Ratings

A piece's current rating is not a column: the radio works it out from these events and from the
tuning in Preferences > Radio, so changing the tuning re-scores the whole history. Only `rated`
events record a rating as such.

## Importing

**Import a history…** reads a file in this format. Only `unix_time` and `action` must be present;
the other columns are optional, are found by the names in the header line (so their order does not
matter) and unknown columns are ignored.

- An event already in the history (same `unix_time`, `action`, `work_title` and
  `recording_title`) is skipped, so importing a file twice changes nothing.
- Works are found again by `work_title` (and `composer` when given), recordings by
  `recording_title`, stations by `station`: each only when exactly one in the library matches. An
  event without a match is still kept, with its titles but without a link, and does not influence
  the radio until it can be linked.
- A line with an unreadable time or an unknown action is skipped and counted in the result.
- The `*_id` columns are not used.

## Example

```
time_utc,unix_time,local_hour,weekday,month,action,fraction_heard,station,composer,work_title,recording_title,weather,temperature,device,mood,event_id,station_id,work_id,media_id
2026-12-16T21:14:05Z,1797455645,16,Wednesday,12,finished,1.000,Baroque,"Bach, Johann Sebastian",Brandenburg Concerto No. 3,I. Allegro,rain,cold,desktop,calm,41,2,17,203
2026-12-16T21:20:11Z,1797456011,16,Wednesday,12,skipped,0.080,Baroque,Telemann,Overture in D,I. Ouverture,rain,cold,web_app,,42,2,23,311
```
