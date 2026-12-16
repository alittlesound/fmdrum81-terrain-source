// Copyright (c) 2026 alittlesound studios LLC.
// Released in this repository under the GNU GPL, version 3 or later (see LICENSE). SPDX-License-Identifier: GPL-3.0-or-later
// HTTPS POST, licence folder and computer name on the Mac (Foundation).
#import <Foundation/Foundation.h>
#include <IOKit/IOKitLib.h>
#include <unistd.h>
#include "als_licence.h"

namespace als {

HttpResult PlatformHttpPost(const std::string& url, const std::string& jsonBody) {
  HttpResult result;
  @autoreleasepool {
    NSURL* u = [NSURL URLWithString:[NSString stringWithUTF8String:url.c_str()]];
    if (!u) { result.error = "bad URL"; return result; }
    NSMutableURLRequest* req = [NSMutableURLRequest requestWithURL:u cachePolicy:NSURLRequestReloadIgnoringLocalCacheData
                                                   timeoutInterval:10.0];
    req.HTTPMethod = @"POST";
    [req setValue:@"application/json" forHTTPHeaderField:@"Content-Type"];
    [req setValue:@"application/json" forHTTPHeaderField:@"Accept"];
    [req setValue:@"2026-10" forHTTPHeaderField:@"Polar-Version"];
    req.HTTPBody = [NSData dataWithBytes:jsonBody.data() length:jsonBody.size()];

    NSURLSessionConfiguration* cfg = [NSURLSessionConfiguration ephemeralSessionConfiguration];
    cfg.timeoutIntervalForRequest = 10.0;
    cfg.timeoutIntervalForResource = 15.0;
    NSURLSession* session = [NSURLSession sessionWithConfiguration:cfg];
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    __block HttpResult* r = &result;
    NSURLSessionDataTask* task = [session dataTaskWithRequest:req
      completionHandler:^(NSData* data, NSURLResponse* response, NSError* error) {
        if (error) {
          r->error = error.localizedDescription.UTF8String ?: "network error";
        } else {
          r->status = (int)((NSHTTPURLResponse*)response).statusCode;
          if (data) r->body.assign((const char*)data.bytes, data.length);
        }
        dispatch_semaphore_signal(done);
      }];
    [task resume];
    if (dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, (int64_t)20 * NSEC_PER_SEC)) != 0) {
      [task cancel];
      dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);   // the handler runs once more, with the cancel error
      result.status = -1;
      if (result.error.empty()) result.error = "timed out";
    }
    [session finishTasksAndInvalidate];
  }
  return result;
}

std::string PlatformLicenceDir() {
  @autoreleasepool {
    NSArray* dirs = NSSearchPathForDirectoriesInDomains(NSApplicationSupportDirectory, NSUserDomainMask, YES);
    NSString* base = dirs.count ? dirs[0] : [NSHomeDirectory() stringByAppendingPathComponent:@"Library/Application Support"];
    return std::string([base stringByAppendingPathComponent:@"alittlesound/Licences"].UTF8String);
  }
}

std::string PlatformComputerName() {
  char name[256] = {};
  if (gethostname(name, sizeof name - 1) != 0 || !name[0]) return "Mac";
  std::string s(name);
  const size_t dot = s.find('.');   // "Adams-Mac-Mini.local" -> "Adams-Mac-Mini"
  if (dot != std::string::npos && dot > 0) s.resize(dot);
  return s;
}

// The Mac's Hardware UUID (System Information > Hardware Overview): fixed for the life of the logic board.
std::string PlatformMachineId() {
  @autoreleasepool {
    io_service_t dev = IOServiceGetMatchingService(MACH_PORT_NULL, IOServiceMatching("IOPlatformExpertDevice"));
    if (!dev) return {};
    CFTypeRef v = IORegistryEntryCreateCFProperty(dev, CFSTR(kIOPlatformUUIDKey), kCFAllocatorDefault, 0);
    IOObjectRelease(dev);
    NSString* uuid = (__bridge_transfer NSString*)v;
    return [uuid isKindOfClass:[NSString class]] ? std::string(uuid.UTF8String) : std::string();
  }
}

}  // namespace als
