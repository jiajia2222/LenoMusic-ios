#import <UIKit/UIKit.h>
#include <stdio.h>
#include <unistd.h>
#include <string.h>
extern int lenolang_run_lenb(const char *filename);
extern void leno_set_data_dir(const char *dir);
extern void vm_set_res_dir(const char *dir);
extern int g_argc;
extern char **g_argv;

@interface ProbeDelegate : UIResponder <UIApplicationDelegate>
@property(nonatomic,strong) UIWindow *window;
@end
@implementation ProbeDelegate
- (BOOL)application:(UIApplication *)application didFinishLaunchingWithOptions:(NSDictionary *)options {
    (void)application; (void)options;
    self.window = [[UIWindow alloc] initWithFrame:UIScreen.mainScreen.bounds];
    UIViewController *vc = [UIViewController new];
    vc.view.backgroundColor = UIColor.systemBackgroundColor;
    UILabel *label = [UILabel new];
    label.translatesAutoresizingMaskIntoConstraints = NO;
    label.numberOfLines = 0;
    label.textAlignment = NSTextAlignmentCenter;
    label.text = @"Leno VM · iOS runtime probe\nRunning bundled Leno bytecode…";
    [vc.view addSubview:label];
    UILayoutGuide *safe = vc.view.safeAreaLayoutGuide;
    [NSLayoutConstraint activateConstraints:@[
        [label.leadingAnchor constraintEqualToAnchor:safe.leadingAnchor constant:24],
        [label.trailingAnchor constraintEqualToAnchor:safe.trailingAnchor constant:-24],
        [label.centerYAnchor constraintEqualToAnchor:safe.centerYAnchor]
    ]];
    self.window.rootViewController = vc;
    [self.window makeKeyAndVisible];
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        NSString *script = [NSBundle.mainBundle pathForResource:@"Probe" ofType:@"lenb"];
        NSString *data = NSSearchPathForDirectoriesInDomains(NSDocumentDirectory, NSUserDomainMask, YES).firstObject;
        if (!script || !data) {
            dispatch_async(dispatch_get_main_queue(), ^{ label.text = @"Probe failed: resources missing"; });
            return;
        }
        NSString *log = [data stringByAppendingPathComponent:@"probe.log"];
        FILE *f = fopen(log.fileSystemRepresentation, "w");
        if (!f) {
            dispatch_async(dispatch_get_main_queue(), ^{ label.text = @"Probe failed: log unavailable"; });
            return;
        }
        fflush(stdout); fflush(stderr);
        int savedOut = dup(STDOUT_FILENO), savedErr = dup(STDERR_FILENO);
        if (savedOut < 0 || savedErr < 0) {
            if (savedOut >= 0) close(savedOut);
            if (savedErr >= 0) close(savedErr);
            fclose(f);
            dispatch_async(dispatch_get_main_queue(), ^{ label.text = @"Probe failed: output capture unavailable"; });
            return;
        }
        if (dup2(fileno(f), STDOUT_FILENO) < 0 || dup2(fileno(f), STDERR_FILENO) < 0) {
            dup2(savedOut, STDOUT_FILENO); dup2(savedErr, STDERR_FILENO);
            close(savedOut); close(savedErr); fclose(f);
            dispatch_async(dispatch_get_main_queue(), ^{ label.text = @"Probe failed: output capture unavailable"; });
            return;
        }
        leno_set_data_dir(data.fileSystemRepresentation);
        vm_set_res_dir(NSBundle.mainBundle.resourcePath.fileSystemRepresentation);
        static char *args[3];
        args[0] = strdup(NSBundle.mainBundle.executablePath.fileSystemRepresentation);
        args[1] = strdup(script.fileSystemRepresentation);
        g_argc = 2; g_argv = args;
        int result = lenolang_run_lenb(script.fileSystemRepresentation);
        fflush(stdout); fflush(stderr);
        dup2(savedOut, STDOUT_FILENO); dup2(savedErr, STDERR_FILENO);
        close(savedOut); close(savedErr); fclose(f);
        NSString *output = [NSString stringWithContentsOfFile:log encoding:NSUTF8StringEncoding error:nil] ?: @"";
        BOOL passed = result == 0 && [output containsString:@"LENO_IOS_PROBE=42"] && [output containsString:@"LENO_IOS_FFI=PASS"];
        NSLog(@"LENO_IOS_PROBE_RESULT=%@", passed ? @"PASS" : @"FAIL");
        dispatch_async(dispatch_get_main_queue(), ^{
            label.text = [NSString stringWithFormat:@"Leno VM · iOS runtime probe\n%@ (exit %d)\n\n%@\n\nNot LenoMusic — runtime validation only.", passed ? @"PASS" : @"FAIL", result, output];
        });
    });
    return YES;
}
@end
int main(int argc, char **argv) {
    @autoreleasepool {
        return UIApplicationMain(argc, argv, nil, NSStringFromClass(ProbeDelegate.class));
    }
}
