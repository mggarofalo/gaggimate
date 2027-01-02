# home-controls Specification

## Purpose

Defines the controls the fork adds to the touch screen's brew, steam, water and grind pages: a standby button in the same place on each, the brew page's profile and adjust buttons stacked above it along the rim, and page icons above the title. Upstream reaches standby through the menu and shows nothing of the other pages. Which control is shown and live when, and what the page icons look like, is in `src/display/ui/default/HomeControlsModel.h`. The buttons are widgets of the design project, and where they sit is in `home_controls` in `scripts/eez/fork_edits.py` (spec `design-project-edits`); `HomeControls.cpp` draws the page icons over the generated screens.

## Requirements

### Requirement: Standby is one tap away on every mode page
The brew, steam, water and grind pages SHALL each show a standby button at the same place on the right. A tap on it SHALL do what the menu's power icon does. It SHALL stay live while a process is active on the page. The place is in `home_controls` in `scripts/eez/fork_edits.py` (spec `design-project-edits`).

#### Scenario: Standby from steam
- **WHEN** the steam page is shown, the machine does not refill the boiler after steam, and the owner taps the standby button
- **THEN** the machine is in standby and the standby screen is shown

#### Scenario: Standby from steam with the Boiler Refill plugin on
- **WHEN** the steam page is shown on a machine that refills the boiler after steam and the owner taps the standby button
- **THEN** the brew page is shown with the refill notice and "Standby follows", and when the refill has ended the machine is in standby and the standby screen is shown, as `boiler-refill` specifies

#### Scenario: Same place on each page
- **WHEN** the owner swipes from water to brew to steam
- **THEN** the standby button is at the same place on all three

#### Scenario: While water runs
- **WHEN** water is being dispensed on the water page and the owner taps the standby button
- **THEN** the water stops and the machine is in standby

### Requirement: The brew page's profile and adjust buttons join the stack
The brew page SHALL show a profile button and an adjust button above the standby button, following the rim, in the order profile, adjust, standby from the top. A tap on profile SHALL open the profile list and a tap on adjust the adjust view, as the two icons beside the profile's name do upstream; those two icons SHALL be hidden. While a process is active on the brew page the two buttons SHALL be dimmed and ignore taps. The steam, water and grind pages SHALL NOT show them.

#### Scenario: Profile
- **WHEN** the brew page is shown and the owner taps the profile button
- **THEN** the profile screen is shown

#### Scenario: Adjust
- **WHEN** the brew page is shown and the owner taps the adjust button
- **THEN** the brew page shows its adjust view

#### Scenario: The old icons
- **WHEN** the brew page is shown
- **THEN** no icon is drawn beside the profile's name

### Requirement: Page icons show where the pages are
Each mode page SHALL show, above its title, one icon per page a swipe offers, in page order, each the icon the menu shows for that mode. The shown page's icon SHALL be in the text colour and 25 % larger than the others, which SHALL be grey. While a swipe would be ignored every icon SHALL be dimmed. Sizes, place and shades are in `src/display/ui/default/HomeControlsModel.h`.

#### Scenario: Three pages
- **WHEN** Grind is not offered and the brew page is shown
- **THEN** the icons are water, brew and steam from the left, the brew icon is in the text colour and 30 px, and the other two are grey and 24 px

#### Scenario: Four pages
- **WHEN** Grind is offered and the water page is shown
- **THEN** the icons are grind, water, brew and steam, and the second is the larger one in the text colour

#### Scenario: Something runs
- **WHEN** water is being dispensed on the water page
- **THEN** every icon is dimmed, and the water icon is still the larger and the brighter

### Requirement: The controls keep out of the way
The buttons and page icons SHALL NOT be shown on the standby, status, menu, info and profile screens, in the brew page's adjust view, or while the brew page asks for confirmation of a warning. Every button's touch area SHALL be 64 px across and lie wholly inside the ring of dial ticks, and no two touch areas SHALL overlap.

#### Scenario: Adjust view
- **WHEN** the brew page shows its adjust view
- **THEN** no side button and no page icon is shown, and the view's own controls work as upstream

#### Scenario: Confirmation
- **WHEN** the brew page asks for confirmation of a warning
- **THEN** no side button and no page icon is shown

### Requirement: Flush has a button on the brew page that asks first
The brew page SHALL show a Flush button on the left, level with the adjust button, with the caption "Flush", in the warning colour while "Flush recommended" is among the warnings. A tap SHALL open the flush caution of `flush-from-confirm` and SHALL NOT start the pump. While a process is active it SHALL be dimmed and ignore taps. No side button or page icon SHALL show while the caution is up.

#### Scenario: Tap
- **WHEN** the brew page is shown with nothing running and the owner taps Flush
- **THEN** the flush caution is shown and nothing is pumped

#### Scenario: Flush recommended
- **WHEN** the brew page is shown and "Flush recommended" is among the warnings
- **THEN** the Flush button is amber

#### Scenario: After a flush
- **WHEN** a flush has run and the brew page is shown again
- **THEN** the Flush button is no longer amber

#### Scenario: Caution up
- **WHEN** the flush caution is shown
- **THEN** no side button and no page icon is shown

### Requirement: The page icons stay clear of the page and take no touches
The row of page icons SHALL be at the same place on every mode page and SHALL NOT overlap the title or the temperature and pressure readouts. The icons SHALL NOT take touches: a tap on one does nothing, and a swipe can start on one.

#### Scenario: The Grind page
- **WHEN** the grind page, whose title sits lower than the others, is shown
- **THEN** the row is where it is on the other pages and overlaps neither the title nor the readouts

#### Scenario: A tap on an icon
- **WHEN** the brew page is shown and the owner taps the steam icon
- **THEN** the brew page stays and the machine stays in brew mode

#### Scenario: A swipe that starts on an icon
- **WHEN** the brew page is shown and the owner swipes left beginning on the row of icons
- **THEN** the steam page is shown, as for a swipe that begins anywhere else
