## MODIFIED Requirements

### Requirement: Page icons show where the pages are
Each mode page SHALL show, above its title, one icon per page a swipe offers, in page order, each the icon the menu shows for that mode. The shown page's icon SHALL be in the text colour and 25 % larger than the others, which SHALL be grey. While a swipe would be ignored every icon SHALL be dimmed. Sizes, place and shades are in `page_icons` in `scripts/eez/fork_edits.py` (spec `design-project-edits`).

#### Scenario: Three pages
- **WHEN** Grind is not offered and the brew page is shown
- **THEN** the icons are water, brew and steam from the left, the brew icon is in the text colour and 30 px, and the other two are grey and 24 px

#### Scenario: Four pages
- **WHEN** Grind is offered and the water page is shown
- **THEN** the icons are grind, water, brew and steam, and the second is the larger one in the text colour

#### Scenario: Something runs
- **WHEN** water is being dispensed on the water page
- **THEN** every icon is dimmed, and the water icon is still the larger and the brighter
