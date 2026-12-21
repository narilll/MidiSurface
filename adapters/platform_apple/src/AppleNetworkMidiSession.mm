#include "ms/platform_apple/AppleNetworkMidiSession.h"

#import <CoreMIDI/CoreMIDI.h>
#import <Foundation/Foundation.h>

#include <string>
#include <utility>

namespace {

constexpr auto* kServiceType = @"_apple-midi._udp";  // RTP-MIDI over Bonjour
constexpr auto* kDomain = @"local.";

NSString* toNs(std::string_view s) {
    return [[NSString alloc] initWithBytes:s.data() length:s.size() encoding:NSUTF8StringEncoding];
}

std::string toStd(NSString* s) { return s != nil ? std::string(s.UTF8String) : std::string(); }

ms::foundation::Error error(std::string code, std::string message) {
    return ms::foundation::Error{
        ms::foundation::ErrorCategory::midi, std::move(code), std::move(message), "", {}};
}

MIDINetworkConnection* connectionNamed(MIDINetworkSession* session, NSString* name) {
    for (MIDINetworkConnection* c in session.connections) {
        if ([c.host.name isEqualToString:name]) {
            return c;
        }
    }
    return nil;
}

}  // namespace

// Turns session notifications and Bonjour browser callbacks into `changed` on main. The owner
// detaches before it is destroyed; a notification already queued then finds no owner.
@interface MSNetworkSessionObserver : NSObject <NSNetServiceBrowserDelegate>
- (instancetype)initWithOwner:(ms::platform_apple::AppleNetworkMidiSession*)owner;
- (void)detach;
- (void)startBrowsing;
- (void)stopBrowsing;
- (NSArray<NSNetService*>*)services;
@end

@implementation MSNetworkSessionObserver {
    ms::platform_apple::AppleNetworkMidiSession* owner_;
    NSNetServiceBrowser* browser_;
    NSMutableArray<NSNetService*>* services_;
    NSArray* tokens_;
}

- (instancetype)initWithOwner:(ms::platform_apple::AppleNetworkMidiSession*)owner {
    if ((self = [super init])) {
        owner_ = owner;
        services_ = [NSMutableArray array];
        __weak MSNetworkSessionObserver* weakSelf = self;
        void (^notify)(NSNotification*) = ^(NSNotification*) {
          [weakSelf notify];
        };
        NSNotificationCenter* centre = NSNotificationCenter.defaultCenter;
        NSOperationQueue* main = NSOperationQueue.mainQueue;
        tokens_ = @[
            [centre addObserverForName:MIDINetworkNotificationSessionDidChange
                                object:nil
                                 queue:main
                            usingBlock:notify],
            [centre addObserverForName:MIDINetworkNotificationContactsDidChange
                                object:nil
                                 queue:main
                            usingBlock:notify]
        ];
    }
    return self;
}

- (void)notify {
    if (owner_ != nullptr) {
        owner_->changed.emit();
    }
}

- (void)detach {
    owner_ = nullptr;
    [self stopBrowsing];
    for (id token in tokens_) {
        [NSNotificationCenter.defaultCenter removeObserver:token];
    }
    tokens_ = @[];
}

- (void)startBrowsing {
    if (browser_ != nil) {
        return;
    }
    browser_ = [[NSNetServiceBrowser alloc] init];
    browser_.delegate = self;  // callbacks on the run loop of this (main) thread
    [browser_ searchForServicesOfType:kServiceType inDomain:kDomain];
}

- (void)stopBrowsing {
    [browser_ stop];
    browser_ = nil;
    [services_ removeAllObjects];
}

- (NSArray<NSNetService*>*)services {
    return services_;
}

- (void)netServiceBrowser:(NSNetServiceBrowser*)browser
           didFindService:(NSNetService*)service
               moreComing:(BOOL)moreComing {
    [services_ addObject:service];
    if (!moreComing) {
        [self notify];
    }
}

- (void)netServiceBrowser:(NSNetServiceBrowser*)browser
         didRemoveService:(NSNetService*)service
               moreComing:(BOOL)moreComing {
    [services_ removeObject:service];
    if (!moreComing) {
        [self notify];
    }
}

// The search fails while the local network permission is undecided or denied, and also on a
// transient mDNS error; NSNetServiceBrowser does not try again by itself.
- (void)netServiceBrowser:(NSNetServiceBrowser*)browser
             didNotSearch:(NSDictionary<NSString*, NSNumber*>*)errorDict {
    [self stopBrowsing];
    __weak MSNetworkSessionObserver* weakSelf = self;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{
      MSNetworkSessionObserver* strong = weakSelf;
      if (strong != nil && strong->owner_ != nullptr && MIDINetworkSession.defaultSession.enabled) {
          [strong startBrowsing];
      }
    });
}

@end

namespace ms::platform_apple {

struct AppleNetworkMidiSession::Impl {
    MSNetworkSessionObserver* observer = nil;
};

AppleNetworkMidiSession::AppleNetworkMidiSession() : impl_(std::make_unique<Impl>()) {
    impl_->observer = [[MSNetworkSessionObserver alloc] initWithOwner:this];
    if (MIDINetworkSession.defaultSession.enabled) {
        [impl_->observer startBrowsing];
    }
}

AppleNetworkMidiSession::~AppleNetworkMidiSession() { [impl_->observer detach]; }

// nil when the process cannot reach CoreMIDI's network driver (seen from a non-GUI shell).
bool AppleNetworkMidiSession::available() const { return MIDINetworkSession.defaultSession != nil; }

void AppleNetworkMidiSession::setEnabled(bool on) {
    MIDINetworkSession* session = MIDINetworkSession.defaultSession;
    if (session == nil) {
        return;
    }
    if (on) {
        [impl_->observer startBrowsing];
    } else {
        [impl_->observer stopBrowsing];
    }
    session.enabled = on;
}

application::NetworkSessionState AppleNetworkMidiSession::state() const {
    MIDINetworkSession* session = MIDINetworkSession.defaultSession;
    application::NetworkSessionState s;
    s.enabled = session.enabled;
    s.sessionName = toStd(session.networkName);
    NSMutableSet<NSString*>* listed = [NSMutableSet set];
    for (MIDINetworkConnection* c in session.connections) {
        if (c.host.name != nil && ![listed containsObject:c.host.name]) {
            [listed addObject:c.host.name];
            s.peers.push_back({toStd(c.host.name), true});
        }
    }
    for (NSNetService* service in [impl_->observer services]) {
        // The browser also finds this app's own session.
        if (![listed containsObject:service.name] &&
            ![service.name isEqualToString:session.networkName]) {
            [listed addObject:service.name];
            s.peers.push_back({toStd(service.name), false});
        }
    }
    return s;
}

foundation::Result<void> AppleNetworkMidiSession::connect(std::string_view peer) {
    MIDINetworkSession* session = MIDINetworkSession.defaultSession;
    NSString* name = toNs(peer);
    if (connectionNamed(session, name) != nil) {
        return {};
    }
    for (NSNetService* service in [impl_->observer services]) {
        if ([service.name isEqualToString:name]) {
            MIDINetworkHost* host = [MIDINetworkHost hostWithName:service.name netService:service];
            if (![session addConnection:[MIDINetworkConnection connectionWithHost:host]]) {
                return error("network.connect_failed", "could not connect to " + std::string(peer));
            }
            return {};
        }
    }
    return error("network.unknown_peer", "no network session named " + std::string(peer));
}

foundation::Result<void> AppleNetworkMidiSession::disconnect(std::string_view peer) {
    MIDINetworkSession* session = MIDINetworkSession.defaultSession;
    MIDINetworkConnection* connection = connectionNamed(session, toNs(peer));
    if (connection == nil) {
        return error("network.unknown_peer", "not connected to " + std::string(peer));
    }
    if (![session removeConnection:connection]) {
        return error("network.disconnect_failed", "could not disconnect from " + std::string(peer));
    }
    return {};
}

}  // namespace ms::platform_apple
