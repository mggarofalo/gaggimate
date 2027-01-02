# network-outage-record Specification

## Purpose

Defines what the display records of its own network outages and where it reports it. Upstream writes its Wi-Fi events, its network watchdog's findings and its heap figures to the serial log only, so a display that went quiet for a while cannot be asked afterwards what happened; the fork keeps a record and sends it with the heap figures.

## Requirements

### Requirement: The display counts what goes wrong with its network
The display SHALL keep, from start to restart: the number of times the station lost the access point and the reason code of the last; the number of watchdog probes that could not be sent and the error code of the last; and the number of times the watchdog asked the station to reconnect.

#### Scenario: The access point drops the station
- **WHEN** the station is disconnected with reason 200
- **THEN** the count of drops rises by one and the last reason is 200

#### Scenario: The watchdog forces a reconnect
- **WHEN** the watchdog asks the station to reconnect
- **THEN** the count of forced reconnects rises by one

### Requirement: The display keeps the last outage
A run of failed probes is one or more watchdog probes in a row that could not be sent; it ends at a probe that is sent. The display SHALL count the runs. For the last run it SHALL keep the uptime at the first failed probe, the time from that probe to the run's last failed probe, and the internal heap's free bytes and largest free block at the first failed probe. These SHALL stay after the run ends, until another begins.

#### Scenario: The display cannot send for 14 seconds
- **WHEN** eight probes in a row, 2 seconds apart from uptime 140 s, cannot be sent, and the next probe is sent
- **THEN** the record shows eight failed probes and one run that began at 140 s and lasted 14 s, with the heap as it was at 140 s

#### Scenario: A later outage
- **WHEN** a second run of failed probes begins
- **THEN** the counts go on from where they were and the last run recorded is the second

### Requirement: The record is reported with the heap figures
The `res:ota-settings` message SHALL carry the record as `net`, with `drops`, `dropReason`, `probeFailures`, `probeError`, `forcedReconnects`, `outages`, `outageAt`, `outageFor`, `outageHeapFree` and `outageHeapLargest`, times in seconds and sizes in bytes. It SHALL also carry `heapMin`, the least the internal heap has had free since the display started.

#### Scenario: A display that has had no outage
- **WHEN** the message is sent on a display whose probes have all been sent and whose station has not dropped
- **THEN** every number in `net` is 0 and `heapMin` is the heap's low-water mark
