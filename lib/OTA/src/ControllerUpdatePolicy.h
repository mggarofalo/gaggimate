#ifndef CONTROLLER_UPDATE_POLICY_H
#define CONTROLLER_UPDATE_POLICY_H

#include "semver.h"
#include <cstring>

// Whether a release is an update for the controller (spec release-channel). No Arduino types:
// test/test_controller_update_policy covers it.
//
// A controller that runs a fork build (its suffix starts with "fork": 1.10.0-fork6, 1.10.0-fork6-3-gabc1234) is
// offered what the display is offered: any release the full comparison ranks above its own version. It reverts an
// image that does not come up by itself (spec image-rollback), and both boards of a release are built from one
// commit.
//
// Any other controller (stock 1.10.0, an untagged upstream build 1.10.0-23-g37ae7f67) is offered a release only
// when its major.minor.patch is newer, the suffix ignored on both sides. So a fork release of its own upstream
// version is not an update for it: nobody chose to put a fork image on that board. A controller that has not
// reported a version is 0.0.0 here, so any real release is an update for it.
namespace controller_update {

// Whether `latest` is a newer upstream version than `installed`: major.minor.patch only.
inline bool newerUpstreamVersion(const semver_t &latest, const semver_t &installed) {
    if (latest.major != installed.major) {
        return latest.major > installed.major;
    }
    if (latest.minor != installed.minor) {
        return latest.minor > installed.minor;
    }
    return latest.patch > installed.patch;
}

// Whether the controller runs one of this fork's builds.
inline bool runsForkBuild(const semver_t &installed) {
    return installed.prerelease != nullptr && std::strncmp(installed.prerelease, "fork", 4) == 0;
}

inline bool required(const semver_t &latest, const semver_t &installed) {
    return runsForkBuild(installed) ? semver_compare(latest, installed) > 0 : newerUpstreamVersion(latest, installed);
}

} // namespace controller_update

#endif
