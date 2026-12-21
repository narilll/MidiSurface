#include "ms/platform_apple/AppleNetworkMidiSession.h"

#import <CoreMIDI/CoreMIDI.h>
#import <Foundation/Foundation.h>
#import <Network/Network.h>
#if TARGET_OS_IOS
#import <UIKit/UIKit.h>
#endif

#include <string>
#include <utility>

namespace {

constexpr auto* kServiceType = @"_apple-midi._udp";  // RTP-MIDI over Bonjour
constexpr auto* kDomain = @"local.";
constexpr auto* kLastPeerKey = @"ms.network.lastPeer";  // MIDI_SPEC.md §12.7
constexpr auto* kSessionProperty = @"apple.midirtp.session";
constexpr auto* kNetworkDriver = @"com.apple.AppleMIDINetworkDriver";
constexpr double kFallbackDelay = 3.0;  // s: browse first, then the remembered address
constexpr double kRetryGap = 2.0;       // s: at most one attempt per gap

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

// The network driver's session entity and its `apple.midirtp.session` dictionary (the classic,
// non-UMP device). MIDIEntityRef 0 when there is none.
MIDIEntityRef sessionEntity(NSDictionary** session) {
    for (ItemCount i = 0, n = MIDIGetNumberOfDevices(); i < n; ++i) {
        const MIDIDeviceRef device = MIDIGetDevice(i);
        CFStringRef driver = nullptr;
        if (MIDIObjectGetStringProperty(device, kMIDIPropertyDriverOwner, &driver) != noErr) {
            continue;
        }
        const bool network = [(__bridge_transfer NSString*)driver isEqualToString:kNetworkDriver];
        for (ItemCount e = 0, m = network ? MIDIDeviceGetNumberOfEntities(device) : 0; e < m; ++e) {
            const MIDIEntityRef entity = MIDIDeviceGetEntity(device, e);
            CFDictionaryRef dict = nullptr;
            if (MIDIObjectGetDictionaryProperty(entity, (__bridge CFStringRef)kSessionProperty,
                                                &dict) == noErr &&
                dict != nullptr) {
                *session = (__bridge_transfer NSDictionary*)dict;
                return entity;
            }
        }
    }
    return 0;
}

// Peer name → driver state ("running", ...) where the driver publishes it; empty otherwise.
NSDictionary<NSString*, NSString*>* driverPeerStates() {
    NSDictionary* session = nil;
    NSMutableDictionary<NSString*, NSString*>* states = [NSMutableDictionary dictionary];
    if (sessionEntity(&session) == 0) {
        return states;
    }
    id peers = session[@"peers"];
    if (![peers isKindOfClass:NSArray.class]) {
        return states;
    }
    for (id peer in static_cast<NSArray*>(peers)) {
        if ([peer isKindOfClass:NSDictionary.class] &&
            [peer[@"name"] isKindOfClass:NSString.class] &&
            [peer[@"state"] isKindOfClass:NSString.class]) {
            states[peer[@"name"]] = peer[@"state"];
        }
    }
    return states;
}

// A listed connection counts as connected unless the driver says its peer is not running.
bool live(MIDINetworkConnection* c, NSDictionary<NSString*, NSString*>* states) {
    NSString* state = states[c.host.name];
    return state == nil || [state isEqualToString:@"running"];
}

std::optional<ms::platform_apple::RememberedPeer> loadPeer() {
    NSDictionary* d = [NSUserDefaults.standardUserDefaults dictionaryForKey:kLastPeerKey];
    if (![d[@"name"] isKindOfClass:NSString.class]) {
        return std::nullopt;
    }
    ms::platform_apple::RememberedPeer p;
    p.name = toStd(d[@"name"]);
    p.service = [d[@"service"] isKindOfClass:NSString.class] ? toStd(d[@"service"]) : "";
    p.address = [d[@"address"] isKindOfClass:NSString.class] ? toStd(d[@"address"]) : "";
    p.port = [d[@"port"] isKindOfClass:NSNumber.class] ? [d[@"port"] unsignedIntValue] : 0;
    return p;
}

}  // namespace

namespace ms::platform_apple {

AutoConnect autoConnectStep(const std::optional<RememberedPeer>& peer, bool enabled, bool connected,
                            bool browsed, bool fallbackDue) {
    if (!peer || !enabled || connected) {
        return AutoConnect::nothing;
    }
    if (browsed) {
        return AutoConnect::service;
    }
    if (!fallbackDue) {
        return AutoConnect::wait;
    }
    return peer->address.empty() ? AutoConnect::name : AutoConnect::address;
}

}  // namespace ms::platform_apple

// Turns session notifications and Bonjour browser callbacks into `changed` on main, remembers the
// connected peer and reconnects it (MIDI_SPEC.md §12.7). The owner detaches before it is
// destroyed; a notification already queued then finds no owner.
@interface MSNetworkSessionObserver : NSObject <NSNetServiceBrowserDelegate>
- (instancetype)initWithOwner:(ms::platform_apple::AppleNetworkMidiSession*)owner;
- (void)detach;
- (void)startBrowsing;
- (void)stopBrowsing;
- (NSArray<NSNetService*>*)services;
- (void)autoConnect;
- (void)sessionChanged;
@end

@implementation MSNetworkSessionObserver {
    ms::platform_apple::AppleNetworkMidiSession* owner_;
    NSNetServiceBrowser* browser_;
    NSMutableArray<NSNetService*>* services_;
    NSArray* tokens_;
    nw_path_monitor_t monitor_;
    NSString* interfaces_;  // the interface set last seen; nil before the first path update
    NSDate* lastAttempt_;
    BOOL fallbackPending_;
}

- (instancetype)initWithOwner:(ms::platform_apple::AppleNetworkMidiSession*)owner {
    if ((self = [super init])) {
        owner_ = owner;
        services_ = [NSMutableArray array];
        __weak MSNetworkSessionObserver* weakSelf = self;
        void (^notify)(NSNotification*) = ^(NSNotification*) {
          [weakSelf sessionChanged];
        };
        NSNotificationCenter* centre = NSNotificationCenter.defaultCenter;
        NSOperationQueue* main = NSOperationQueue.mainQueue;
        NSMutableArray* tokens = [NSMutableArray arrayWithArray:@[
            [centre addObserverForName:MIDINetworkNotificationSessionDidChange
                                object:nil
                                 queue:main
                            usingBlock:notify],
            [centre addObserverForName:MIDINetworkNotificationContactsDidChange
                                object:nil
                                 queue:main
                            usingBlock:notify]
        ]];
#if TARGET_OS_IOS
        [tokens addObject:[centre addObserverForName:UIApplicationWillEnterForegroundNotification
                                              object:nil
                                               queue:main
                                          usingBlock:^(NSNotification*) {
                                            [weakSelf autoConnect];
                                          }]];
#endif
        tokens_ = tokens;
        monitor_ = nw_path_monitor_create();
        nw_path_monitor_set_queue(monitor_, dispatch_get_main_queue());
        nw_path_monitor_set_update_handler(monitor_, ^(nw_path_t path) {
          [weakSelf pathChanged:path];
        });
        nw_path_monitor_start(monitor_);
    }
    return self;
}

- (void)notify {
    if (owner_ != nullptr) {
        owner_->changed.emit();
    }
}

- (void)sessionChanged {
    [self rememberConnection];
    [self notify];
}

- (void)detach {
    owner_ = nullptr;
    [self stopBrowsing];
    for (id token in tokens_) {
        [NSNotificationCenter.defaultCenter removeObserver:token];
    }
    tokens_ = @[];
    if (monitor_ != nil) {
        nw_path_monitor_cancel(monitor_);
        monitor_ = nil;
    }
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

// --- remembered peer and auto-connect (MIDI_SPEC.md §12.7) ---

- (void)rememberConnection {
    MIDINetworkSession* session = MIDINetworkSession.defaultSession;
    MIDINetworkConnection* c = session.connections.anyObject;
    if (c == nil || c.host.name == nil) {
        return;
    }
    NSDictionary* old = [NSUserDefaults.standardUserDefaults dictionaryForKey:kLastPeerKey];
    NSMutableDictionary* d =
        [NSMutableDictionary dictionaryWithDictionary:@{@"name" : c.host.name}];
    d[@"service"] = c.host.netServiceName.length > 0 ? c.host.netServiceName
                    : [old[@"name"] isEqual:c.host.name] && old[@"service"] != nil ? old[@"service"]
                                                                                   : c.host.name;
    if (c.host.address.length > 0 && c.host.port != 0) {
        d[@"address"] = c.host.address;
        d[@"port"] = @(c.host.port);
    } else if ([old[@"name"] isEqual:c.host.name] && old[@"address"] != nil) {
        d[@"address"] = old[@"address"];
        d[@"port"] = old[@"port"];
    }
    if (![d isEqualToDictionary:old]) {
        [NSUserDefaults.standardUserDefaults setObject:d forKey:kLastPeerKey];
    }
}

- (NSNetService*)browsedService:(NSString*)name {
    for (NSNetService* s in services_) {
        if ([s.name isEqualToString:name]) {
            return s;
        }
    }
    return nil;
}

- (void)autoConnect {
    [self autoConnectFallbackDue:NO];
}

- (void)autoConnectFallbackDue:(BOOL)due {
    MIDINetworkSession* session = MIDINetworkSession.defaultSession;
    const auto peer = loadPeer();
    NSString* name = peer ? toNs(peer->name) : nil;
    NSString* service = peer && !peer->service.empty() ? toNs(peer->service) : name;
    MIDINetworkConnection* existing = name != nil ? connectionNamed(session, name) : nil;
    const bool connected = existing != nil && live(existing, driverPeerStates());
    NSNetService* browsed = service != nil ? [self browsedService:service] : nil;
    const auto step =
        ms::platform_apple::autoConnectStep(peer, session.enabled, connected, browsed != nil, due);
    if (step == ms::platform_apple::AutoConnect::nothing) {
        return;
    }
    if (step == ms::platform_apple::AutoConnect::wait) {
        if (fallbackPending_) {
            return;
        }
        fallbackPending_ = YES;
        __weak MSNetworkSessionObserver* weakSelf = self;
        dispatch_after(
            dispatch_time(DISPATCH_TIME_NOW, static_cast<int64_t>(kFallbackDelay * NSEC_PER_SEC)),
            dispatch_get_main_queue(), ^{
              MSNetworkSessionObserver* strong = weakSelf;
              if (strong != nil && strong->owner_ != nullptr) {
                  strong->fallbackPending_ = NO;
                  [strong autoConnectFallbackDue:YES];
              }
            });
        return;
    }
    if (lastAttempt_ != nil && -lastAttempt_.timeIntervalSinceNow < kRetryGap) {
        return;
    }
    lastAttempt_ = [NSDate date];
    MIDINetworkHost* host = nil;
    if (step == ms::platform_apple::AutoConnect::service) {
        host = [MIDINetworkHost hostWithName:name netService:browsed];
    } else if (step == ms::platform_apple::AutoConnect::address) {
        host = [MIDINetworkHost hostWithName:name address:toNs(peer->address) port:peer->port];
    } else {
        host = [MIDINetworkHost hostWithName:name netServiceName:service netServiceDomain:kDomain];
    }
    if (existing != nil) {
        [session removeConnection:existing];  // listed, but its peer is not running
    }
    [session addConnection:[MIDINetworkConnection connectionWithHost:host]];
}

// A changed interface set (cable unplugged, Wi-Fi joined): connections made over a vanished
// interface stay listed while nothing flows, so each is added again through Bonjour.
- (void)pathChanged:(nw_path_t)path {
    NSMutableArray<NSString*>* names = [NSMutableArray array];
    nw_path_enumerate_interfaces(path, ^bool(nw_interface_t interface) {
      [names addObject:@(nw_interface_get_name(interface))];
      return true;
    });
    [names sortUsingSelector:@selector(compare:)];
    NSString* now = [names componentsJoinedByString:@","];
    NSString* before = interfaces_;
    interfaces_ = now;
    if (before == nil || [before isEqualToString:now]) {
        return;
    }
    MIDINetworkSession* session = MIDINetworkSession.defaultSession;
    for (MIDINetworkConnection* c in session.connections.allObjects) {
        NSString* service = c.host.netServiceName.length > 0 ? c.host.netServiceName : c.host.name;
        NSNetService* browsed = [self browsedService:service];
        MIDINetworkHost* host = browsed != nil
                                    ? [MIDINetworkHost hostWithName:c.host.name netService:browsed]
                                    : [MIDINetworkHost hostWithName:c.host.name
                                                     netServiceName:service
                                                   netServiceDomain:kDomain];
        [session removeConnection:c];
        [session addConnection:[MIDINetworkConnection connectionWithHost:host]];
    }
    lastAttempt_ = nil;
    [self autoConnect];
}

// --- browser ---

- (void)netServiceBrowser:(NSNetServiceBrowser*)browser
           didFindService:(NSNetService*)service
               moreComing:(BOOL)moreComing {
    [services_ addObject:service];
    if (!moreComing) {
        [self notify];
        [self autoConnect];  // the remembered peer may just have reappeared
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
    [impl_->observer sessionChanged];  // a connection that survived the app remembered at once
    if (MIDINetworkSession.defaultSession.enabled) {
        [impl_->observer startBrowsing];
        [impl_->observer autoConnect];  // launch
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
    if (on) {
        [impl_->observer autoConnect];  // also the foreground path (AppFacade::resume)
    }
}

application::NetworkSessionState AppleNetworkMidiSession::state() const {
    MIDINetworkSession* session = MIDINetworkSession.defaultSession;
    application::NetworkSessionState s;
    s.enabled = session.enabled;
    s.sessionName = toStd(session.networkName);
    NSDictionary<NSString*, NSString*>* states = driverPeerStates();
    NSMutableSet<NSString*>* listed = [NSMutableSet set];
    for (MIDINetworkConnection* c in session.connections) {
        if (c.host.name != nil && ![listed containsObject:c.host.name]) {
            [listed addObject:c.host.name];
            s.peers.push_back({toStd(c.host.name), live(c, states)});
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
    MIDINetworkConnection* existing = connectionNamed(session, name);
    if (existing != nil && live(existing, driverPeerStates())) {
        return {};
    }
    for (NSNetService* service in [impl_->observer services]) {
        if ([service.name isEqualToString:name]) {
            if (existing != nil) {
                [session removeConnection:existing];  // a dead path: connect afresh
            }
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
    // The user's choice: stop reconnecting to it.
    [NSUserDefaults.standardUserDefaults removeObjectForKey:kLastPeerKey];
    return {};
}

std::optional<bool> AppleNetworkMidiSession::acceptsEveryone() const {
#if TARGET_OS_OSX
    constexpr long kJoinPolicyAnyone = 2;  // MIDINetworkConnectionPolicy_Anyone
    NSDictionary* session = nil;
    if (sessionEntity(&session) == 0) {
        return std::nullopt;
    }
    return ([session[@"flags"] longValue] & 1) != 0 &&
           [session[@"join-policy"] longValue] == kJoinPolicyAnyone;
#else
    return std::nullopt;  // iPadOS and iOS: the system decides; the Mac connected fine
#endif
}

foundation::Result<void> AppleNetworkMidiSession::acceptEveryone() {
#if TARGET_OS_OSX
    NSDictionary* session = nil;
    const MIDIEntityRef entity = sessionEntity(&session);
    if (entity == 0) {
        return error("network.unavailable", "the network MIDI driver is not available");
    }
    NSMutableDictionary* wanted = [session mutableCopy];
    wanted[@"flags"] = @([session[@"flags"] longValue] | 1);
    wanted[@"join-policy"] = @2;  // MIDINetworkConnectionPolicy_Anyone
    if (MIDIObjectSetDictionaryProperty(entity, (__bridge CFStringRef)kSessionProperty,
                                        (__bridge CFDictionaryRef)wanted) != noErr) {
        return error("network.policy_failed", "could not change who may connect");
    }
    changed.emit();
    return {};
#else
    return error("network.unavailable", "this platform has no such setting");
#endif
}

}  // namespace ms::platform_apple
