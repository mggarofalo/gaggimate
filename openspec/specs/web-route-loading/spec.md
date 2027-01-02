# web-route-loading Specification

## Purpose

Defines what the web UI does when the code of a page, or of a Settings tab, fails to load. The web UI loads each as its own file the first time it is opened. Upstream asks for the file once and keeps the result, so one lost transfer leaves the page area empty until a reload, with nothing said; the fork asks again, and says so when that fails too.

## Requirements

### Requirement: A page whose code fails to load is asked for again
When the file holding a page of the web UI, or a tab of Settings, fails to load, the web UI SHALL ask for it again after 1 second and, if that fails too, once more after a further 3 seconds. A stylesheet that failed to load with the file SHALL be asked for again before each further attempt. When an attempt succeeds the page SHALL be shown as if the first had.

#### Scenario: The first transfer is lost
- **WHEN** Settings is opened from the navigation and the first request for its file fails
- **THEN** the web UI asks for the file again and shows Settings, with no reload

#### Scenario: A stylesheet is lost with it
- **WHEN** the first request for a page's stylesheet fails
- **THEN** the stylesheet is asked for again and is applied when the page is shown

### Requirement: A page that cannot be loaded says so
When every attempt to load a page's or tab's file has failed, the web UI SHALL show, where the page would be, that the page could not be loaded, with a button that reloads the web UI. The navigation SHALL stay in use. The notice SHALL stay for that page until the web UI is reloaded.

#### Scenario: The file never arrives
- **WHEN** a page is opened and all three requests for its file fail
- **THEN** the page area says the page could not be loaded and offers Reload, and the navigation still opens other pages

#### Scenario: Reload after the display is back
- **WHEN** Reload is pressed and the display now sends the file
- **THEN** the page is shown

#### Scenario: A Settings tab
- **WHEN** a Settings tab is opened and all three requests for its file fail
- **THEN** the tab area says the page could not be loaded and offers Reload
