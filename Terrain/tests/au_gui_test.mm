// Hosts the installed Terrain Audio Unit like Logic does with a MIDI FX: instantiate, initialize, open its Cocoa
// editor at 100% (1200 x 612), click the LFOs button (the window grows to 1200 x 840), then play eight seconds of
// transport at 120 BPM and check that the drum notes come out (C1, D1, F#1 on channel 10, the defaults), that they
// stop when the transport stops, that a second instance given the first one's saved state plays exactly the same
// notes, and that the three fills at 0 silence it. Then opens it out of process, as Logic on Apple silicon hosts
// MIDI FX, and checks its editor draws. Saves pictures of the editor.
// Usage: au_gui_test before.png after.png out-of-process.png
// SPDX-License-Identifier: GPL-3.0-or-later
#import <Cocoa/Cocoa.h>
#import <AudioToolbox/AudioToolbox.h>
#import <AudioUnit/AUCocoaUIView.h>
#import <CoreAudioKit/CoreAudioKit.h>
#include <cmath>
#include <cstdio>
#include <vector>

#ifndef AU_SUBTYPE
  #define AU_SUBTYPE 'TrRn'   // the test build passes -DAU_SUBTYPE='...' (its own ID, config.h)
#endif

static const int kViewH = 612, kViewHOpen = 840;
static const AudioUnitParameterID kParamFillBD = 3;   // the order of EParams in src/TerrainParams.h

static void pump(double sec) { [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:sec]]; }

// counts dark (buttons that are on, knob bodies) and light pixels
static bool Capture(NSWindow* w, NSView* v, const char* path, long* green, long* light) {
  NSBitmapImageRep* rep = nil;
  char cmd[512];
  snprintf(cmd, sizeof cmd, "screencapture -x -o -l %ld /tmp/terrain_editor_cap.png", (long)[w windowNumber]);
  NSData* data = system(cmd) == 0 ? [NSData dataWithContentsOfFile:@"/tmp/terrain_editor_cap.png"] : nil;
  if (data) rep = [NSBitmapImageRep imageRepWithData:data];
  if (!rep) {
    rep = [v bitmapImageRepForCachingDisplayInRect:v.bounds];
    [v cacheDisplayInRect:v.bounds toBitmapImageRep:rep];
    printf("capture: cacheDisplayInRect\n");
  }
  *green = *light = 0;
  for (NSInteger y = 0; y < rep.pixelsHigh; y += 4)
    for (NSInteger x = 0; x < rep.pixelsWide; x += 4) {
      NSColor* c = [[rep colorAtX:x y:y] colorUsingColorSpace:[NSColorSpace sRGBColorSpace]];
      if (!c) continue;
      if (c.redComponent + c.greenComponent + c.blueComponent < 0.6) (*green)++;
      if (c.redComponent + c.greenComponent + c.blueComponent > 2.4) (*light)++;
    }
  if (path) {
    NSData* png = [rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
    [png writeToFile:[NSString stringWithUTF8String:path] atomically:YES];
    printf("saved %s (%ld x %ld)\n", path, (long)rep.pixelsWide, (long)rep.pixelsHigh);
  }
  return true;
}

// ---- a host: transport and MIDI output (one per instance)
struct Host {
  double sampleTime = 0, tempo = 120, rate = 44100;
  bool playing = true;
  int ons = 0, offs = 0, wrong = 0;
  std::vector<int> notes;   // note numbers of the note-ons, in order
};

static OSStatus BeatAndTempo(void* h, Float64* beat, Float64* tempo) {
  Host* H = (Host*)h;
  if (beat) *beat = H->sampleTime / H->rate * H->tempo / 60.0;
  if (tempo) *tempo = H->tempo;
  return noErr;
}
static OSStatus Transport2(void* h, Boolean* playing, Boolean* recording, Boolean* changed, Float64* sampleInTimeline,
                           Boolean* cycling, Float64* cycleStart, Float64* cycleEnd) {
  Host* H = (Host*)h;
  if (playing) *playing = H->playing;
  if (recording) *recording = false;
  if (changed) *changed = false;
  if (sampleInTimeline) *sampleInTimeline = H->sampleTime;
  if (cycling) *cycling = false;
  if (cycleStart) *cycleStart = 0;
  if (cycleEnd) *cycleEnd = 0;
  return noErr;
}
static OSStatus Transport1(void* h, Boolean* playing, Boolean* changed, Float64* sampleInTimeline, Boolean* cycling,
                           Float64* cycleStart, Float64* cycleEnd) {
  return Transport2(h, playing, nullptr, changed, sampleInTimeline, cycling, cycleStart, cycleEnd);
}
static OSStatus MusicalTime(void*, UInt32* deltaNext, Float32* num, UInt32* den, Float64* downBeat) {
  if (deltaNext) *deltaNext = 0;
  if (num) *num = 4;
  if (den) *den = 4;
  if (downBeat) *downBeat = 0;
  return noErr;
}
static OSStatus MidiOut(void* h, const AudioTimeStamp*, UInt32, const MIDIPacketList* list) {
  Host* H = (Host*)h;
  const MIDIPacket* p = &list->packet[0];
  for (UInt32 i = 0; i < list->numPackets; i++) {
    for (UInt16 k = 0; k + 2 < p->length; k += 3) {
      const Byte s = p->data[k] & 0xF0;
      if (s == 0x90 && p->data[k + 2] > 0) {
        H->ons++; H->notes.push_back(p->data[k + 1]);
        const int n = p->data[k + 1];
        if ((n != 36 && n != 38 && n != 42) || (p->data[k] & 15) != 9) H->wrong++;
      }
      else if (s == 0x80 || (s == 0x90 && p->data[k + 2] == 0)) H->offs++;
    }
    p = MIDIPacketNext(p);
  }
  return noErr;
}

static AudioUnit Open(Host& H) {
  AudioComponentDescription d = { kAudioUnitType_MIDIProcessor, AU_SUBTYPE, 'Alts', 0, 0 };
  AudioComponent c = AudioComponentFindNext(nullptr, &d);
  if (!c) { printf("FAIL: the AU (aumi TrRn Alts) was not found\n"); return nullptr; }
  AudioUnit au = nullptr;
  if (AudioComponentInstanceNew(c, &au)) { printf("FAIL: no instance\n"); return nullptr; }
  UInt32 maxFrames = 512; AudioUnitSetProperty(au, kAudioUnitProperty_MaximumFramesPerSlice, kAudioUnitScope_Global, 0, &maxFrames, sizeof maxFrames);
  HostCallbackInfo hc = {};
  hc.hostUserData = &H;
  hc.beatAndTempoProc = BeatAndTempo;
  hc.musicalTimeLocationProc = MusicalTime;
  hc.transportStateProc = Transport1;     // iPlug2 reads this one; Logic provides both
  hc.transportStateProc2 = Transport2;
  AudioUnitSetProperty(au, kAudioUnitProperty_HostCallbacks, kAudioUnitScope_Global, 0, &hc, sizeof hc);
  AUMIDIOutputCallbackStruct mo = { MidiOut, &H };
  if (AudioUnitSetProperty(au, kAudioUnitProperty_MIDIOutputCallback, kAudioUnitScope_Global, 0, &mo, sizeof mo)) { printf("FAIL: no MIDI output callback\n"); return nullptr; }
  if (AudioUnitInitialize(au)) { printf("FAIL: initialize\n"); return nullptr; }
  return au;
}

static bool Render(AudioUnit au, Host& H, int blocks) {
  static float L[512], R[512];
  struct { AudioBufferList list; AudioBuffer second; } abl;
  AudioTimeStamp ts = {}; ts.mFlags = kAudioTimeStampSampleTimeValid;
  for (int i = 0; i < blocks; i++) {
    abl.list.mNumberBuffers = 2;
    abl.list.mBuffers[0] = { 1, sizeof L, L }; abl.second = { 1, sizeof R, R };
    AudioUnitRenderActionFlags fl = 0;
    ts.mSampleTime = H.sampleTime;
    const OSStatus r = AudioUnitRender(au, &fl, &ts, 0, 512, &abl.list);
    if (r) { printf("FAIL: render %d\n", (int)r); return false; }
    H.sampleTime += 512;
  }
  return true;
}

static void Click(NSWindow* w, NSView* v, float lx, float ly) {
  NSView* target = v;
  while (target.subviews.count) target = target.subviews[0];
  const NSPoint inView = NSMakePoint(lx * 0.75, target.isFlipped ? ly * 0.75 : target.bounds.size.height - ly * 0.75);
  const NSPoint inWin = [target convertPoint:inView toView:nil];
  for (NSEventType t : { NSEventTypeLeftMouseDown, NSEventTypeLeftMouseUp }) {
    NSEvent* ev = [NSEvent mouseEventWithType:t location:inWin modifierFlags:0 timestamp:[[NSProcessInfo processInfo] systemUptime]
                                 windowNumber:w.windowNumber context:nil eventNumber:0 clickCount:1 pressure:1];
    [w sendEvent:ev];
    pump(0.2);
  }
}

int main(int argc, char** argv)
{
  @autoreleasepool {
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
    Host H;
    AudioUnit au = Open(H);
    if (!au) return 1;

    // the editor, as Logic gets it
    AudioUnitCocoaViewInfo vi; UInt32 sz = sizeof vi;
    OSStatus e = AudioUnitGetProperty(au, kAudioUnitProperty_CocoaUI, kAudioUnitScope_Global, 0, &vi, &sz);
    if (e) { printf("FAIL: no CocoaUI property (%d)\n", (int)e); return 1; }
    NSURL* url = (__bridge NSURL*)vi.mCocoaAUViewBundleLocation;
    NSString* cls = (__bridge NSString*)vi.mCocoaAUViewClass[0];
    NSBundle* b = [NSBundle bundleWithURL:url];
    Class factoryClass = [b classNamed:cls];
    if (!factoryClass) { printf("FAIL: view factory class not found\n"); return 1; }
    id<AUCocoaUIBase> factory = [[factoryClass alloc] init];
    NSView* v = [factory uiViewForAudioUnit:au withSize:NSMakeSize(0, 0)];
    if (!v) { printf("FAIL: the AU returned no editor view\n"); return 1; }
    printf("view: %.0f x %.0f\n", v.frame.size.width, v.frame.size.height);
    if (std::fabs(v.frame.size.width - 1200) > 1 || std::fabs(v.frame.size.height - kViewH) > 1) { printf("FAIL: expected 1200 x %d (100%%)\n", kViewH); return 1; }

    NSWindow* w = [[NSWindow alloc] initWithContentRect:v.frame styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
    [w setContentView:v];
    [w makeKeyAndOrderFront:nil];
    [NSApp activateIgnoringOtherApps:YES];
    pump(3.0);
    long g0 = 0, light = 0, g1 = 0;
    Capture(w, v, argc > 1 ? argv[1] : nullptr, &g0, &light);
    printf("before: dark %ld, light %ld\n", g0, light);
    if (g0 < 100 || light < 1000) { printf("FAIL: the editor drew (almost) nothing\n"); return 1; }
    Click(w, v, 85, 761);       // the LFOs button (layout pixels): the drawer opens and the window grows
    pump(1.0);
    printf("after the click: %.0f x %.0f\n", v.frame.size.width, v.frame.size.height);
    if (std::fabs(v.frame.size.height - kViewHOpen) > 1) { printf("FAIL: the LFO drawer didn't open (expected 1200 x %d)\n", kViewHOpen); return 1; }
    [w setContentSize:v.frame.size];
    pump(1.0);
    Capture(w, v, argc > 2 ? argv[2] : nullptr, &g1, &light);
    printf("after the click: dark %ld\n", g1);
    if (g1 <= g0) { printf("FAIL: the open drawer drew nothing more\n"); return 1; }

    // eight seconds of transport: four bars of the default pattern (Drums, X and Y in the middle, fills at 50 %)
    pump(0.5);
    if (!Render(au, H, (int)(8.0 * H.rate / 512))) return 1;
    printf("MIDI out: %d note-ons, %d note-offs\n", H.ons, H.offs);
    if (H.ons < 24 || H.ons > 4 * 96) { printf("FAIL: expected 24-384 notes (four bars of up to 3 x 32 steps)\n"); return 1; }
    if (H.wrong) { printf("FAIL: %d notes weren't C1, D1 or F#1 on channel 10\n", H.wrong); return 1; }
    H.playing = false;
    if (!Render(au, H, 4)) return 1;
    const int onsWhenStopped = H.ons;
    if (!Render(au, H, 200)) return 1;
    if (H.ons != onsWhenStopped) { printf("FAIL: notes after stopping\n"); return 1; }
    if (H.offs < H.ons) { printf("FAIL: %d notes never ended\n", H.ons - H.offs); return 1; }

    // the saved state: a second instance plays the same notes from the top
    CFPropertyListRef state = nullptr; sz = sizeof state;
    if (AudioUnitGetProperty(au, kAudioUnitProperty_ClassInfo, kAudioUnitScope_Global, 0, &state, &sz) || !state) { printf("FAIL: no saved state\n"); return 1; }
    Host H2;
    AudioUnit au2 = Open(H2);
    if (!au2) return 1;
    if (AudioUnitSetProperty(au2, kAudioUnitProperty_ClassInfo, kAudioUnitScope_Global, 0, &state, sizeof state)) { printf("FAIL: state not accepted\n"); return 1; }
    CFRelease(state);
    pump(0.3);
    if (!Render(au2, H2, (int)(8.0 * H2.rate / 512))) return 1;
    printf("restored instance: %d note-ons\n", H2.ons);
    if (H2.notes != H.notes) { printf("FAIL: the restored instance played different notes\n"); return 1; }

    // the three fills at 0: silence
    for (AudioUnitParameterID f = kParamFillBD; f < kParamFillBD + 3; f++) AudioUnitSetParameter(au2, f, kAudioUnitScope_Global, 0, 0.f, 0);
    H2.sampleTime = 0; H2.ons = 0;
    if (!Render(au2, H2, 4)) return 1;   // (a jump back to the start ends what was sounding)
    H2.ons = 0;
    if (!Render(au2, H2, (int)(4.0 * H2.rate / 512))) return 1;
    if (H2.ons != 0) { printf("FAIL: %d notes with the fills at 0\n", H2.ons); return 1; }

    [w orderOut:nil];
    AudioUnitUninitialize(au2); AudioComponentInstanceDispose(au2);
    AudioUnitUninitialize(au); AudioComponentInstanceDispose(au);
    printf("editor, MIDI output and saved state OK\n");

    // Out of process, the way Logic on Apple silicon hosts MIDI FX: the plug-in runs in Apple's hosting
    // service and the host gets its editor through a view controller.
    AudioComponentDescription d = { kAudioUnitType_MIDIProcessor, AU_SUBTYPE, 'Alts', 0, 0 };
    __block AUAudioUnit* remote = nil;
    __block NSError* remoteErr = nil;
    [AUAudioUnit instantiateWithComponentDescription:d options:kAudioComponentInstantiation_LoadOutOfProcess
                                   completionHandler:^(AUAudioUnit* unit, NSError* err) { remote = unit; remoteErr = err; }];
    for (int i = 0; i < 100 && !remote && !remoteErr; i++) pump(0.1);
    if (!remote) { printf("FAIL: could not load the AU out of process (%s)\n", remoteErr ? remoteErr.localizedDescription.UTF8String : "timeout"); return 1; }
    NSError* allocErr = nil;
    if (![remote allocateRenderResourcesAndReturnError:&allocErr]) {
      // The self-hosted runner (a background service on the studio Mac) can't set up any AU out of process
      // (the released builds fail there the same way; in a logged-in session it works). Report it and stop
      // this part of the test, as the synth editors' tests do.
      printf("WARNING: out of process: render resources (%s). This runner can't host AUs out of process; "
             "the out-of-process editor was not checked.\n", allocErr.localizedDescription.UTF8String);
      return 0;
    }
    printf("out of process: loaded, %lu output bus(es)\n", (unsigned long)remote.outputBusses.count);
    __block NSViewController* vc = nil;
    __block bool answered = false;
    [remote requestViewControllerWithCompletionHandler:^(NSViewController* c) { vc = c; answered = true; }];
    for (int i = 0; i < 100 && !answered; i++) pump(0.1);
    if (!vc) { printf("FAIL: out of process (as Logic hosts MIDI FX): no editor\n"); return 1; }
    NSView* rv = vc.view;
    NSSize vsz = vc.preferredContentSize;
    if (vsz.width < 10) vsz = rv.frame.size;
    printf("out of process: editor %.0f x %.0f\n", vsz.width, vsz.height);
    if (vsz.width < 600 || vsz.height < 300) { printf("FAIL: out of process: the editor is too small (%.0f x %.0f)\n", vsz.width, vsz.height); return 1; }
    NSWindow* w2 = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, vsz.width, vsz.height) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
    [w2 setContentViewController:vc];
    [w2 makeKeyAndOrderFront:nil];
    pump(3.0);
    long rgreen = 0, rlight = 0;
    Capture(w2, w2.contentView, argc > 3 ? argv[3] : nullptr, &rgreen, &rlight);
    printf("out of process: dark %ld, light %ld\n", rgreen, rlight);
    if (rlight < 1000 || rgreen < 20) { printf("FAIL: out of process: the editor drew (almost) nothing\n"); return 1; }
    [w2 orderOut:nil];
    [remote deallocateRenderResources];
    printf("out-of-process editor OK\n");
  }
  return 0;
}
