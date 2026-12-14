/*
 * tone-play: plays 16-bit stereo PCM WAV files through the default output unit (CoreAudio),
 * one after another, and prints per file: rate, frames, the file's length and the wall time from
 * start to the last frame handed over. Tiger has no command-line player (afplay came with 10.5).
 * Built on the G5 against the 10.4 SDK. Usage: tone-play FILE.wav...
 */
#include <AudioUnit/AudioUnit.h>
#include <CoreServices/CoreServices.h>
#include <libkern/OSByteOrder.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/time.h>

typedef struct {
  SInt16          *data;     /* interleaved stereo, host byte order */
  UInt32           frames;
  UInt32           pos;
  volatile int     done;
} Clip;

static double now(void) {
  struct timeval tv;
  gettimeofday(&tv, NULL);
  return tv.tv_sec + tv.tv_usec / 1e6;
}

static UInt32 le32(const unsigned char *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((UInt32)p[3] << 24); }
static UInt16 le16(const unsigned char *p) { return p[0] | (p[1] << 8); }

/* Reads a canonical PCM WAV: 2 channels, 16 bits. Returns 0 on success. */
static int readWav(const char *path, Clip *c, UInt32 *rate) {
  FILE *f = fopen(path, "rb");
  unsigned char h[12], ch[8];
  int haveFmt = 0;
  if (!f) return 1;
  if (fread(h, 1, 12, f) != 12 || memcmp(h, "RIFF", 4) || memcmp(h + 8, "WAVE", 4)) { fclose(f); return 2; }
  while (fread(ch, 1, 8, f) == 8) {
    UInt32 len = le32(ch + 4);
    if (!memcmp(ch, "fmt ", 4)) {
      unsigned char fm[16];
      if (len < 16 || fread(fm, 1, 16, f) != 16) { fclose(f); return 3; }
      if (le16(fm) != 1 || le16(fm + 2) != 2 || le16(fm + 14) != 16) { fclose(f); return 4; }
      *rate = le32(fm + 4);
      haveFmt = 1;
      if (len > 16) fseek(f, len - 16, SEEK_CUR);
    } else if (!memcmp(ch, "data", 4)) {
      UInt32 i;
      if (!haveFmt) { fclose(f); return 5; }
      c->data = malloc(len);
      if (!c->data || fread(c->data, 1, len, f) != len) { fclose(f); return 6; }
      c->frames = len / 4;
      for (i = 0; i < c->frames * 2; i++) c->data[i] = (SInt16)OSSwapLittleToHostInt16(c->data[i]);
      fclose(f);
      return 0;
    } else {
      fseek(f, len + (len & 1), SEEK_CUR);
    }
  }
  fclose(f);
  return 7;
}

static OSStatus render(void *ref, AudioUnitRenderActionFlags *flags, const AudioTimeStamp *ts,
                       UInt32 bus, UInt32 n, AudioBufferList *io) {
  Clip   *c    = (Clip *)ref;
  SInt16 *out  = (SInt16 *)io->mBuffers[0].mData;
  UInt32  left = c->frames - c->pos;
  UInt32  k    = (n < left) ? n : left;
  memcpy(out, c->data + 2 * c->pos, k * 4);
  if (k < n) {
    memset(out + 2 * k, 0, (n - k) * 4);
    c->done = 1;
  }
  c->pos += k;
  return noErr;
}

static int play(const char *path) {
  Clip c;
  UInt32 rate = 0;
  int e;
  ComponentDescription desc;
  Component comp;
  AudioUnit unit;
  AURenderCallbackStruct cb;
  AudioStreamBasicDescription fmt;
  double t0, t1;

  memset(&c, 0, sizeof c);
  if ((e = readWav(path, &c, &rate)) != 0) { fprintf(stderr, "%s: not a 16-bit stereo WAV (%d)\n", path, e); return 1; }
  memset(&desc, 0, sizeof desc);
  desc.componentType         = kAudioUnitType_Output;
  desc.componentSubType      = kAudioUnitSubType_DefaultOutput;
  desc.componentManufacturer = kAudioUnitManufacturer_Apple;
  comp = FindNextComponent(NULL, &desc);
  if (!comp || OpenAComponent(comp, &unit) != noErr) { fprintf(stderr, "no default output unit\n"); return 1; }
  cb.inputProc       = render;
  cb.inputProcRefCon = &c;
  memset(&fmt, 0, sizeof fmt);
  fmt.mSampleRate       = rate;
  fmt.mFormatID         = kAudioFormatLinearPCM;
  fmt.mFormatFlags      = kLinearPCMFormatFlagIsSignedInteger | kLinearPCMFormatFlagIsPacked | kLinearPCMFormatFlagIsBigEndian;
  fmt.mBytesPerPacket   = 4;
  fmt.mFramesPerPacket  = 1;
  fmt.mBytesPerFrame    = 4;
  fmt.mChannelsPerFrame = 2;
  fmt.mBitsPerChannel   = 16;
  if ((e = AudioUnitSetProperty(unit, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &cb, sizeof cb)) != noErr ||
      (e = AudioUnitSetProperty(unit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &fmt, sizeof fmt)) != noErr ||
      (e = AudioUnitInitialize(unit)) != noErr) {
    fprintf(stderr, "%s: output unit setup failed (%d)\n", path, e);
    CloseComponent(unit);
    return 1;
  }
  t0 = now();
  if ((e = AudioOutputUnitStart(unit)) != noErr) { fprintf(stderr, "%s: start failed (%d)\n", path, e); return 1; }
  while (!c.done) usleep(5000);
  t1 = now();
  usleep(250000);                       /* let the last buffers play out */
  AudioOutputUnitStop(unit);
  AudioUnitUninitialize(unit);
  CloseComponent(unit);
  printf("%s: %u Hz, %u frames, %.3f s in the file, %.3f s handed over\n",
         path, (unsigned)rate, (unsigned)c.frames, (double)c.frames / rate, t1 - t0);
  fflush(stdout);
  free(c.data);
  return 0;
}

int main(int argc, char **argv) {
  int i, rc = 0;
  if (argc < 2) { fprintf(stderr, "usage: tone-play FILE.wav...\n"); return 2; }
  for (i = 1; i < argc; i++) rc |= play(argv[i]);
  return rc;
}
