#include "ms/platform_apple/AppGroup.h"

#import <Foundation/Foundation.h>

namespace ms::platform_apple {

std::string resolveAppGroup(const std::string& compiled,
                            const std::vector<std::string>& altAppGroups) {
    for (const auto& g : altAppGroups) {
        if (g == compiled || g.rfind(compiled + ".", 0) == 0) {
            return g;
        }
    }
    return compiled;
}

std::string resolveAppGroup(const std::string& compiled) {
    std::vector<std::string> alt;
    id groups = [NSBundle.mainBundle objectForInfoDictionaryKey:@"ALTAppGroups"];
    if ([groups isKindOfClass:NSArray.class]) {
        for (id g in groups) {
            if ([g isKindOfClass:NSString.class]) {
                alt.emplace_back([g UTF8String]);
            }
        }
    }
    return resolveAppGroup(compiled, alt);
}

}  // namespace ms::platform_apple
