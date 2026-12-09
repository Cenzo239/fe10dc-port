/* iOS side of the cloud saves (cloud.cpp): the app's iCloud container and downloading files
   iCloud has evicted. Needs the iCloud Documents entitlement (port/ios/fe10.entitlements with
   FE10_ICLOUD_CONTAINER, docs/port/IOS.md "iCloud"); without it the container is nil and the
   menu reports iCloud as unavailable. */
#import <Foundation/Foundation.h>

#include <string>
#include <unistd.h>

extern "C" const char* fe10_cloud_container_path(const char* ident) {
    static std::string path;
    static bool done;
    if (done) return path.c_str();
    done = true;
    @autoreleasepool {
        NSString* i = ident && *ident ? [NSString stringWithUTF8String:ident] : nil;
        /* may block while iCloud sets up the container: called from the game thread, never the main thread */
        NSURL* u = [[NSFileManager defaultManager] URLForUbiquityContainerIdentifier:i];
        if (!u && i) u = [[NSFileManager defaultManager] URLForUbiquityContainerIdentifier:nil];
        if (u) path = u.path.UTF8String;
    }
    return path.c_str();
}

/* placeholders ".<name>.icloud" of evicted files: ask for the download and wait up to 10 s */
extern "C" void fe10_cloud_download(const char* dir) {
    @autoreleasepool {
        NSFileManager* fm = [NSFileManager defaultManager];
        NSString* d = [NSString stringWithUTF8String:dir];
        NSMutableArray<NSString*>* want = [NSMutableArray array];
        for (NSString* n in [fm contentsOfDirectoryAtPath:d error:nil]) {
            if ([n hasPrefix:@"."] && [n hasSuffix:@".icloud"]) {
                NSString* real = [[n substringFromIndex:1] stringByDeletingPathExtension];
                NSURL* u = [NSURL fileURLWithPath:[d stringByAppendingPathComponent:real]];
                [fm startDownloadingUbiquitousItemAtURL:u error:nil];
                [want addObject:[d stringByAppendingPathComponent:real]];
            }
        }
        for (int i = 0; i < 100 && want.count; i++) {
            usleep(100000);
            NSMutableArray<NSString*>* left = [NSMutableArray array];
            for (NSString* p in want)
                if (![fm fileExistsAtPath:p]) [left addObject:p];
            want = left;
        }
    }
}
