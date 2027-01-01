## MODIFIED Requirements

### Requirement: A swipe does not interrupt
A left or right swipe SHALL do nothing while a brew, steam, water or grind process is active, and while the brew screen shows the confirmation of a warning or the flush caution. It SHALL NOT change mode on the standby, status, menu and info screens. A swipe up SHALL open the menu as before, and left and right on the profile screen SHALL change profile as before.

#### Scenario: Water running
- **WHEN** the water screen is shown, water is being dispensed, and the owner swipes left
- **THEN** the water keeps running and the water screen stays

#### Scenario: Standby
- **WHEN** the standby screen is shown and the owner swipes left
- **THEN** the standby screen stays and the machine stays in standby: a swipe is not a tap (`touch-guards`)

#### Scenario: Swipe up
- **WHEN** the steam screen is shown and the owner swipes up
- **THEN** the menu is shown

#### Scenario: Flush caution
- **WHEN** the flush caution is shown on the brew page and the owner swipes left
- **THEN** the caution stays and the machine stays in brew mode
