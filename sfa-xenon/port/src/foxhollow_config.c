#include "foxhollow_config.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __XSDK__
static char sCfgKeys[32][64];
static char sCfgVals[32][256];
static int sCfgCount;
static int sCfgLoaded;

static const char* fhConfigGet(const char* name) {
  if (!sCfgLoaded) {
    FILE* file;
    char line[320];
    sCfgLoaded = 1;
    file = fopen("game:\\foxhollow.cfg", "r");
    if (file != NULL) {
      while (fgets(line, sizeof(line), file) != NULL && sCfgCount < 32) {
        char* eq = strchr(line, '=');
        char* end;
        if (eq == NULL || eq == line) {
          continue;
        }
        *eq = '\0';
        end = eq + 1 + strlen(eq + 1);
        while (end > line && (end[-1] == '\n' || end[-1] == '\r')) {
          *--end = '\0';
        }
        if (strlen(line) >= sizeof(sCfgKeys[0]) || strlen(eq + 1) >= sizeof(sCfgVals[0])) {
          continue;
        }
        memcpy(sCfgKeys[sCfgCount], line, strlen(line) + 1);
        memcpy(sCfgVals[sCfgCount], eq + 1, strlen(eq + 1) + 1);
        sCfgCount++;
      }
      fclose(file);
    }
  }
  for (int i = 0; i < sCfgCount; i++) {
    if (strcmp(sCfgKeys[i], name) == 0) {
      return sCfgVals[i];
    }
  }
  return getenv(name);
}
#else
#define fhConfigGet getenv
#endif

#define FH_ASPECT_NARROW (4.0f / 3.0f)
#define FH_ASPECT_WIDE (16.0f / 9.0f)
#define FH_DEFAULT_FRAME_LIMIT 60

static int sLoaded;
static FhScreenStyle sScreenStyle;
static int sFullscreen;
static int sVsync = 1;
static int sFrameLimit = FH_DEFAULT_FRAME_LIMIT;
static f32 sRenderScale;
static AuroraBackend sBackend = BACKEND_AUTO;
static int sRevision;
static int sLanguage = -1;
static char sMemoryCardPath[1024];
static int sHasMemoryCardPath;
static char sAutosavePath[1024];
static int sHasAutosavePath;
static char sUserPath[1024];
static int sHasUserPath;
static char sCachePath[1024];
static int sHasCachePath;

static int read_flag(const char* name, int fallback) {
  const char* value = fhConfigGet(name);
  if (value == NULL || value[0] == '\0') {
    return fallback;
  }
  if (strcmp(value, "0") == 0 || strcmp(value, "false") == 0 || strcmp(value, "off") == 0) {
    return 0;
  }
  return 1;
}

static int read_path(const char* name, char* out, size_t capacity) {
  const char* value = fhConfigGet(name);
  size_t length;
  if (value == NULL || value[0] == '\0') {
    return 0;
  }
  length = strlen(value);
  if (length + 1 >= capacity) {
    return 0;
  }
  memcpy(out, value, length);
  out[length] = '\0';
  return 1;
}

static int parse_language(const char* value) {
  static const char* const codes[] = {"en", "fr", "de", "it", NULL, "es"};
  size_t i;
  if (value == NULL || value[0] == '\0') {
    return -1;
  }
  for (i = 0; i < sizeof(codes) / sizeof(codes[0]); i++) {
    if (codes[i] != NULL && strcmp(value, codes[i]) == 0) {
      return (int)i;
    }
  }
  return -1;
}

static AuroraBackend parse_backend(const char* value) {
  static const struct {
    const char* name;
    AuroraBackend backend;
  } backends[] = {
      {"auto", BACKEND_AUTO},         {"d3d11", BACKEND_D3D11},   {"d3d12", BACKEND_D3D12},
      {"metal", BACKEND_METAL},       {"vulkan", BACKEND_VULKAN}, {"opengl", BACKEND_OPENGL},
      {"opengles", BACKEND_OPENGLES}, {"webgpu", BACKEND_WEBGPU}, {"null", BACKEND_NULL},
  };
  size_t i;
  if (value == NULL || value[0] == '\0') {
    return BACKEND_AUTO;
  }
  for (i = 0; i < sizeof(backends) / sizeof(backends[0]); i++) {
    if (strcmp(value, backends[i].name) == 0) {
      return backends[i].backend;
    }
  }
  return BACKEND_AUTO;
}

static void load(void) {
  const char* style;
  const char* frameLimit;
  const char* revision;
  const char* renderScale;

  if (sLoaded) {
    return;
  }
  sLoaded = 1;

  style = fhConfigGet("FOXHOLLOW_SCREEN_STYLE");
  if (style != NULL) {
    if (strcmp(style, "wide") == 0) {
      sScreenStyle = FH_SCREEN_STYLE_WIDE;
    } else if (strcmp(style, "narrow") == 0) {
      sScreenStyle = FH_SCREEN_STYLE_NARROW;
    }
  }

  sFullscreen = read_flag("FOXHOLLOW_FULLSCREEN", 0);
  sVsync = read_flag("FOXHOLLOW_VSYNC", 1);

  revision = fhConfigGet("FOXHOLLOW_REV");
  if (revision != NULL && revision[0] != '\0') {
    if (strcmp(revision, "0") == 0) {
      sRevision = 0;
    } else if (strcmp(revision, "1") == 0) {
      sRevision = 1;
    } else {
      sRevision = -1;
    }
  }

  sLanguage = parse_language(fhConfigGet("FOXHOLLOW_LANGUAGE"));
  sBackend = parse_backend(fhConfigGet("FOXHOLLOW_RENDERER"));

  sHasMemoryCardPath = read_path("FOXHOLLOW_MEMORY_CARD", sMemoryCardPath, sizeof(sMemoryCardPath));
  sHasAutosavePath = read_path("FOXHOLLOW_AUTOSAVE", sAutosavePath, sizeof(sAutosavePath));
#ifdef __XSDK__
  if (!sHasAutosavePath) {
    const char* fallback = "game:\\saves\\autosave.bin";
    memcpy(sAutosavePath, fallback, strlen(fallback) + 1);
    sHasAutosavePath = 1;
  }
#endif
  sHasUserPath = read_path("FOXHOLLOW_USER_DIR", sUserPath, sizeof(sUserPath));
  sHasCachePath = read_path("FOXHOLLOW_CACHE_DIR", sCachePath, sizeof(sCachePath));

  frameLimit = fhConfigGet("FOXHOLLOW_FRAME_LIMIT");
  if (frameLimit != NULL && frameLimit[0] != '\0') {
    sFrameLimit = atoi(frameLimit);
    if (sFrameLimit < 0) {
      sFrameLimit = FH_DEFAULT_FRAME_LIMIT;
    }
  }

  renderScale = fhConfigGet("FOXHOLLOW_RENDER_SCALE");
  if (renderScale != NULL && renderScale[0] != '\0') {
    sRenderScale = (f32)atof(renderScale);
    if (sRenderScale < 0.0f) {
      sRenderScale = 0.0f;
    }
  }
}

FhScreenStyle fhConfigScreenStyle(void) {
  load();
  return sScreenStyle;
}

int fhConfigScreenStyleIsForced(void) { return fhConfigScreenStyle() != FH_SCREEN_STYLE_AUTO; }

int fhConfigScreenStyleIsWide(void) { return fhConfigScreenStyle() == FH_SCREEN_STYLE_WIDE; }

f32 fhConfigDisplayAspect(void) {
  switch (fhConfigScreenStyle()) {
  case FH_SCREEN_STYLE_WIDE:
    return FH_ASPECT_WIDE;
  case FH_SCREEN_STYLE_NARROW:
    return FH_ASPECT_NARROW;
  default:
    return FH_ASPECT_NARROW;
  }
}

int fhConfigFullscreen(void) {
  load();
  return sFullscreen;
}

int fhConfigVsync(void) {
  load();
  return sVsync;
}

int fhConfigFrameLimit(void) {
  load();
  return sFrameLimit;
}

f32 fhConfigRenderScale(void) {
  load();
  return sRenderScale;
}

AuroraBackend fhConfigBackend(void) {
  load();
  return sBackend;
}

int fhConfigRevision(void) {
  load();
  return sRevision;
}

int fhConfigLanguage(void) {
  load();
  return sLanguage;
}

const char* fhConfigMemoryCardPath(void) {
  load();
  return sHasMemoryCardPath ? sMemoryCardPath : NULL;
}

const char* fhConfigAutosavePath(void) {
  load();
  return sHasAutosavePath ? sAutosavePath : NULL;
}

const char* fhConfigUserPath(void) {
  load();
  return sHasUserPath ? sUserPath : NULL;
}

const char* fhConfigCachePath(void) {
  load();
  return sHasCachePath ? sCachePath : NULL;
}
