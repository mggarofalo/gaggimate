# flush-from-confirm Specification

## Purpose

Defines the flush answer on the pre-brew confirm step. Upstream's step lists "Flush recommended" with the other warnings and offers back or start; to flush, the owner goes back and finds the flush elsewhere, and nothing says what a flush needs. In the fork the step, on the touch screen and in the web UI, offers "Flush" whenever it lists that warning, with a caution to have the drip tray in place and no portafilter locked in. The answer runs the display's existing flush and starts no brew. The touch screen's button is built in code under the generated overlay (`src/display/ui/default/FlushPrompt.cpp`); the web UI's is in `web/src/pages/Home/BrewConfirmModal.jsx`.

## Requirements

### Requirement: The confirm step offers a flush when it lists "Flush recommended"
When a start from brew mode asks for confirmation and "Flush recommended" is among the warnings listed, the touch screen's overlay and the web UI's dialog SHALL offer a "Flush" answer beside back and start, and SHALL show with it a caution to have the drip tray in place and no portafilter locked in ("Drip tray in place, no portafilter" on the touch screen; a sentence in the web UI). When "Flush recommended" is not listed, neither the answer nor the caution SHALL show.

#### Scenario: Flush pending with another warning at error level
- **WHEN** a flush is pending at warn level, the steam valve reminder is active at error level, and the owner starts a brew
- **THEN** the confirm step lists both, and shows the caution and the "Flush" answer

#### Scenario: No flush pending
- **WHEN** a flush ran, the steam valve reminder is active at error level, and the owner starts a brew
- **THEN** the confirm step shows back and start only, placed as upstream places them

#### Scenario: Flush warning ignored
- **WHEN** the flush warning's level is ignore
- **THEN** the confirm step never shows the "Flush" answer

#### Scenario: Hold-to-flush
- **WHEN** the flush duration is 0 (flush while held) and the owner presses and holds "Flush"
- **THEN** the flush runs until the release, on the touch screen and in the web UI

#### Scenario: Double tap on start
- **WHEN** the owner taps the brew screen's start button twice in quick succession and the step appears between the taps
- **THEN** the second tap does not start a flush

### Requirement: The flush answer runs the existing flush and starts no brew
Choosing "Flush" SHALL start the same flush as the display's other flush controls, close the confirm step on every UI, and SHALL NOT start a brew. No second confirmation SHALL be asked. When the flush ends, the touch screen SHALL be on the brew screen and the web UI on the dashboard, with "Flush recommended" no longer active.

#### Scenario: Flush from the touch screen
- **WHEN** the owner taps "Flush" on the overlay
- **THEN** the flush runs for the configured duration, the overlay is gone, and afterwards the brew screen shows no flush warning

#### Scenario: Brew after the flush
- **WHEN** the flush has ended and the owner starts a brew while another error-level warning is still active
- **THEN** the confirm step appears again without "Flush recommended" and without the "Flush" answer

#### Scenario: Another UI has the step open
- **WHEN** the step is open on the touch screen and in the web UI, and "Flush" is chosen on one
- **THEN** it closes on both
