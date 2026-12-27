## MODIFIED Requirements

### Requirement: Profile image uploads check the origin themselves
The profile image upload SHALL discard body data from a request whose origin is not allowed or whose client-pairing token is refused (see `client-pairing`), because upload bodies arrive before the server-wide checks run. The token SHALL be checked once per request, so the upload's own check and the server-wide check do not count the same counter twice.

#### Scenario: Cross-site image upload
- **WHEN** a page on another site posts a profile image
- **THEN** nothing is written to storage and the request is answered 403

#### Scenario: Unpaired image upload while pairing is required
- **WHEN** pairing is required and a client posts a profile image with no token
- **THEN** nothing is written to storage and the request is answered 401

#### Scenario: Signed image upload
- **WHEN** a paired client posts a profile image with a valid token
- **THEN** the image is stored and the request is not refused as a replay
