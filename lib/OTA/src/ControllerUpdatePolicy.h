#ifndef CONTROLLER_UPDATE_POLICY_H
#define CONTROLLER_UPDATE_POLICY_H

#include "semver.h"

// Whether a release is an update for the controller. No Arduino types: test/test_controller_update_policy covers it.
//
// Only major.minor.patch counts. The suffix after '-' is ignored on both sides, so a fork release of the
// controller's own upstream version (1.10.0-fork4 over 1.10.0) is not a controller update, while the full
// comparison in update_required() still offers it to the display. A controller that has not reported a version
// is 0.0.0 here, so any real release is an update for it.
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

inline bool required(const semver_t &latest, const semver_t &installed) { return newerUpstreamVersion(latest, installed); }

} // namespace controller_update

#endif
