# profile-ids Specification

## Purpose

Defines which profile ids the display accepts. An id becomes the name of the profile's file and image on storage, and upstream used it unchecked, so an id such as `../settings` reached other files. The rule is in `src/display/core/ProfileId.h` and is applied in `ProfileManager` and to profile images.

## Requirements

### Requirement: A profile id is a plain file name
A profile id SHALL be 1 to 64 characters, each a letter, a digit, `-` or `_`.

#### Scenario: Generated id
- **WHEN** an id is `3f2c9a1e-7b4d-4e8a-9c1f-2a6b5d4e3f10`
- **THEN** it is valid

#### Scenario: Path traversal
- **WHEN** an id is `../settings`
- **THEN** it is not valid

#### Scenario: Too long
- **WHEN** an id has 65 characters
- **THEN** it is not valid

### Requirement: Operations on an invalid id fail without touching storage
Loading, saving, deleting, checking the existence of, and reading or writing the image of a profile with an invalid id SHALL fail, and SHALL NOT open, create or remove any file.

#### Scenario: Delete with a traversal id
- **WHEN** a client asks to delete profile `../settings`
- **THEN** the request fails and no file is removed

#### Scenario: Save with an invalid id
- **WHEN** a client saves a profile whose id is `a/b`
- **THEN** the save fails and no file is written
