#pragma once

#include <string>
#include <vector>

namespace ms::platform_apple {

// The App Group id this process is entitled to. AltStore re-signs the app and the appex with
// "<compiled id>.<TEAM>" and records it in the Info.plist array ALTAppGroups; any other signer
// (Xcode) leaves the key out, and the compiled id is right. First entry with the compiled id as
// prefix wins; none: the compiled id.
[[nodiscard]] std::string resolveAppGroup(const std::string& compiled,
                                          const std::vector<std::string>& altAppGroups);

// The same, reading ALTAppGroups from the main bundle's Info.plist (the appex's own in the appex).
[[nodiscard]] std::string resolveAppGroup(const std::string& compiled);

}  // namespace ms::platform_apple
