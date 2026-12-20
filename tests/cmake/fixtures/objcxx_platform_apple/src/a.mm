#import <Foundation/Foundation.h>

int ms_objcxx_anchor() {
    @autoreleasepool {
        return static_cast<int>([[NSString stringWithUTF8String:"x"] length]) - 1;
    }
}
