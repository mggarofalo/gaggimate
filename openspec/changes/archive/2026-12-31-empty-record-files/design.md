## Decisions

### What counts as a record

`flight_recorder::holdsRecord` is true when a file starts with the format line, `# gaggimate flight record v1`. `flight_recorder::housekeeping` takes every file with a record's name and says which to delete (those that hold no record, then the surplus among the rest) and what the next record's number is. The plugin reads the first bytes of each file, at most five of them, and does what it says.

LittleFS commits a file's content when a sync or close succeeds, and the writer's first sync follows the header and the whole ring. So a record's file on flash is either empty or holds the header and every report from before the trip. That is why the format line is enough to tell a record with history from a file without.

### Should the rows nearest the trip become durable sooner?

No, not in this change.

- Measured so far: nothing durable 0.61 s after the trip, a complete first write (26,320 bytes) at 2.12 s. The true figure is somewhere between, and the new log line will give it.
- The cost of losing that race is now one record without rows, which is deleted at the next start. It can no longer cost another record.
- To lose it, the display has to lose power within a second or two of the trip. In the incident this recorder was built for, power was cut 7 s after the trip. The controller cuts the heater, not the display's supply.
- Syncing in chronological chunks makes the oldest rows durable first and the newest later than today, because each sync is another metadata commit.
- Writing the newest rows first does make them durable sooner (a few KB instead of 27), but the record is then out of time order. The format, the spec, the simulator test and every reader would have to deal with that, for a window of about a second.

Revisit if the measured figure is well above a second: the option to take then is a first sync of the header and the newest ten seconds, with the file's row order declared in the header.
