#!/usr/bin/env python3
"""Writes ios/ColditzEscape.xcodeproj. Only needed after adding or removing source files."""
import hashlib
import os

HERE = os.path.dirname(os.path.abspath(__file__))
NAME = "ColditzEscape"

APP = ["main.m", "AppDelegate.m", "GameViewController.m", "ControlsView.m", "HelpViewController.m",
       "Renderer.m", "AudioOutput.m", "Shaders.metal"]
APP_HEADERS = ["AppDelegate.h", "GameViewController.h", "ControlsView.h", "HelpViewController.h", "Renderer.h", "AudioOutput.h"]
ENGINE = ["conf.c", "dictionary.c", "game.c", "getopt.c", "graphics.c", "iniparser.c", "low-level.c", "main.c", "md5.c", "soundplayer.c"]
PORT = ["embed.c", "softgl.c", "audio_mixer.c"]
PORT_HEADERS = ["colditz_embed.h", "embed_internal.h", "softgl.h", "GL/glut.h"]
FRAMEWORKS = ["AVFoundation", "GameController", "Metal", "MetalKit", "QuartzCore", "UIKit"]
TYPES = {".c": "sourcecode.c.c", ".m": "sourcecode.c.objc", ".h": "sourcecode.c.h", ".metal": "sourcecode.metal",
         ".plist": "text.plist.xml", ".xcassets": "folder.assetcatalog", ".xcprivacy": "text.xml", ".txt": "text"}


def uid(*key):
    return hashlib.md5("/".join(key).encode()).hexdigest()[:24].upper()


def q(s):
    return '"%s"' % str(s).replace("\\", "\\\\").replace('"', '\\"')


objects = []


def obj(key, isa, fields):
    objects.append((isa, uid(key), fields))
    return uid(key)


def arr(items):
    return "(\n" + "".join("\t\t\t\t%s,\n" % i for i in items) + "\t\t\t)"


def file_ref(path, name=None, kind=None, tree="SOURCE_ROOT"):
    kind = kind or TYPES[os.path.splitext(path)[1]]
    return obj("ref/" + path, "PBXFileReference", {"lastKnownFileType": q(kind), "name": q(name or os.path.basename(path)),
                                                  "path": q(path), "sourceTree": q(tree)})


def build_file(path):
    return obj("build/" + path, "PBXBuildFile", {"fileRef": uid("ref/" + path)})


def group(name, children):
    return obj("group/" + name, "PBXGroup", {"children": arr(children), "name": q(name), "sourceTree": q("<group>")})


def settings(d):
    return "{\n" + "".join("\t\t\t\t%s = %s;\n" % (k, arr(q(i) for i in v) if isinstance(v, list) else q(v))
                             for k, v in sorted(d.items())) + "\t\t\t}"


def config_list(key, common, debug, release):
    ids = []
    for name, extra in (("Debug", debug), ("Release", release)):
        ids.append(obj("config/%s/%s" % (key, name), "XCBuildConfiguration",
                       {"buildSettings": settings({**common, **extra}), "name": name}))
    return obj("configs/" + key, "XCConfigurationList", {"buildConfigurations": arr(ids), "defaultConfigurationIsVisible": "0",
                                                         "defaultConfigurationName": "Release"})


app = ["App/" + f for f in APP]
engine = ["../" + f for f in ENGINE]
port = ["../port/" + f for f in PORT]
resources = ["App/Assets.xcassets", "App/PrivacyInfo.xcprivacy", "../LICENSING.txt", "../docs/licenses/GPL/LICENSE.txt"]
data = "../Colditz Escape"

for f in app + ["App/" + f for f in APP_HEADERS] + engine + port + ["../port/" + f for f in PORT_HEADERS] + resources + ["App/Info.plist"]:
    file_ref(f)
file_ref(data, kind="folder")
for f in FRAMEWORKS:
    file_ref("System/Library/Frameworks/%s.framework" % f, kind="wrapper.framework", tree="SDKROOT")
product = obj("product", "PBXFileReference", {"explicitFileType": q("wrapper.application"), "includeInIndex": "0",
                                              "path": q(NAME + ".app"), "sourceTree": "BUILT_PRODUCTS_DIR"})

ref = lambda p: uid("ref/" + p)
frameworks = ["System/Library/Frameworks/%s.framework" % f for f in FRAMEWORKS]
main_group = group("Colditz Escape", [
    group("App", [ref("App/" + f) for f in APP_HEADERS + APP] + [ref("App/Assets.xcassets"), ref("App/Info.plist"), ref("App/PrivacyInfo.xcprivacy")]),
    group("Port layer", [ref("../port/" + f) for f in PORT_HEADERS + PORT]),
    group("Engine", [ref(f) for f in engine]),
    group("Resources", [ref(data), ref("../LICENSING.txt"), ref("../docs/licenses/GPL/LICENSE.txt")]),
    group("Frameworks", [ref(f) for f in frameworks]),
    group("Products", [product])])


def phase(isa, files):
    return obj("phase/" + isa, isa, {"buildActionMask": "2147483647", "files": arr(build_file(f) for f in files),
                                     "runOnlyForDeploymentPostprocessing": "0"})


phases = [phase("PBXSourcesBuildPhase", app + port + engine), phase("PBXFrameworksBuildPhase", frameworks),
          phase("PBXResourcesBuildPhase", resources + [data])]

project_common = {
    "ALWAYS_SEARCH_USER_PATHS": "NO", "CLANG_ENABLE_MODULES": "YES", "CLANG_ENABLE_OBJC_ARC": "YES",
    "CLANG_ENABLE_OBJC_WEAK": "YES", "GCC_C_LANGUAGE_STANDARD": "gnu11", "GCC_NO_COMMON_BLOCKS": "YES",
    "IPHONEOS_DEPLOYMENT_TARGET": "15.0", "SDKROOT": "iphoneos", "ENABLE_USER_SCRIPT_SANDBOXING": "YES",
    "COPY_PHASE_STRIP": "NO"}
target_common = {
    "ASSETCATALOG_COMPILER_APPICON_NAME": "AppIcon", "CODE_SIGN_STYLE": "Automatic", "CURRENT_PROJECT_VERSION": "1",
    "DEVELOPMENT_TEAM": "", "GENERATE_INFOPLIST_FILE": "NO", "HEADER_SEARCH_PATHS": ["$(inherited)", "$(SRCROOT)/../port"],
    "INFOPLIST_FILE": "App/Info.plist", "LD_RUNPATH_SEARCH_PATHS": ["$(inherited)", "@executable_path/Frameworks"],
    "MARKETING_VERSION": "1.4.0", "PRODUCT_BUNDLE_IDENTIFIER": "com.example.colditzescape", "PRODUCT_NAME": "$(TARGET_NAME)",
    "SUPPORTED_PLATFORMS": "iphoneos iphonesimulator", "SUPPORTS_MACCATALYST": "NO", "TARGETED_DEVICE_FAMILY": "1,2",
    # the engine includes <GL/glut.h>, which must be the one in port/
    "USE_HEADERMAP": "NO"}

target = obj("target", "PBXNativeTarget", {
    "buildConfigurationList": config_list("target", target_common,
                                          {"GCC_PREPROCESSOR_DEFINITIONS": ["DEBUG=1", "COLDITZ_EMBEDDED=1", "$(inherited)"]},
                                          {"GCC_PREPROCESSOR_DEFINITIONS": ["COLDITZ_EMBEDDED=1", "$(inherited)"]}),
    "buildPhases": arr(phases), "buildRules": arr([]), "dependencies": arr([]), "name": NAME, "productName": NAME,
    "productReference": product, "productType": q("com.apple.product-type.application")})
project = obj("project", "PBXProject", {
    "attributes": "{\n\t\t\t\tBuildIndependentTargetsInParallel = 1;\n\t\t\t\tLastUpgradeCheck = 1500;\n\t\t\t}",
    "buildConfigurationList": config_list("project", project_common,
                                          {"DEBUG_INFORMATION_FORMAT": "dwarf", "ENABLE_TESTABILITY": "YES", "GCC_OPTIMIZATION_LEVEL": "0",
                                           "ONLY_ACTIVE_ARCH": "YES", "MTL_ENABLE_DEBUG_INFO": "INCLUDE_SOURCE"},
                                          {"DEBUG_INFORMATION_FORMAT": "dwarf-with-dsym", "ENABLE_NS_ASSERTIONS": "NO",
                                           "MTL_ENABLE_DEBUG_INFO": "NO", "VALIDATE_PRODUCT": "YES"}),
    "compatibilityVersion": q("Xcode 14.0"), "developmentRegion": "en", "hasScannedForEncodings": "0",
    "knownRegions": arr(["en", "Base"]), "mainGroup": main_group, "productRefGroup": uid("group/Products"),
    "projectDirPath": q(""), "projectRoot": q(""), "targets": arr([target])})

out = ["// !$*UTF8*$!\n{\n\tarchiveVersion = 1;\n\tclasses = {\n\t};\n\tobjectVersion = 56;\n\tobjects = {\n"]
for isa in sorted({o[0] for o in objects}):
    out.append("\n/* Begin %s section */\n" % isa)
    for _, i, fields in sorted((o for o in objects if o[0] == isa), key=lambda o: o[1]):
        out.append("\t\t%s = {\n\t\t\tisa = %s;\n" % (i, isa))
        out += ["\t\t\t%s = %s;\n" % kv for kv in fields.items()]
        out.append("\t\t};\n")
    out.append("/* End %s section */\n" % isa)
out.append("\t};\n\trootObject = %s;\n}\n" % project)

proj = os.path.join(HERE, NAME + ".xcodeproj")
os.makedirs(os.path.join(proj, "xcshareddata", "xcschemes"), exist_ok=True)
with open(os.path.join(proj, "project.pbxproj"), "w") as f:
    f.write("".join(out))

buildable = ('<BuildableReference BuildableIdentifier = "primary" BlueprintIdentifier = "%s" BuildableName = "%s.app" '
             'BlueprintName = "%s" ReferencedContainer = "container:%s.xcodeproj"></BuildableReference>') % (target, NAME, NAME, NAME)
with open(os.path.join(proj, "xcshareddata", "xcschemes", NAME + ".xcscheme"), "w") as f:
    f.write('''<?xml version="1.0" encoding="UTF-8"?>
<Scheme LastUpgradeVersion = "1500" version = "1.7">
   <BuildAction parallelizeBuildables = "YES" buildImplicitDependencies = "YES">
      <BuildActionEntries>
         <BuildActionEntry buildForTesting = "YES" buildForRunning = "YES" buildForProfiling = "YES" buildForArchiving = "YES" buildForAnalyzing = "YES">
            %(b)s
         </BuildActionEntry>
      </BuildActionEntries>
   </BuildAction>
   <LaunchAction buildConfiguration = "Debug" selectedDebuggerIdentifier = "Xcode.DebuggerFoundation.Debugger.LLDB" selectedLauncherIdentifier = "Xcode.DebuggerFoundation.Launcher.LLDB" launchStyle = "0" useCustomWorkingDirectory = "NO" ignoresPersistentStateOnLaunch = "NO" debugDocumentVersioning = "YES" debugServiceExtension = "internal" allowLocationSimulation = "YES">
      <BuildableProductRunnable runnableDebuggingMode = "0">
         %(b)s
      </BuildableProductRunnable>
   </LaunchAction>
   <ProfileAction buildConfiguration = "Release" shouldUseLaunchSchemeArgsEnv = "YES" savedToolIdentifier = "" useCustomWorkingDirectory = "NO" debugDocumentVersioning = "YES">
      <BuildableProductRunnable runnableDebuggingMode = "0">
         %(b)s
      </BuildableProductRunnable>
   </ProfileAction>
   <AnalyzeAction buildConfiguration = "Debug"></AnalyzeAction>
   <ArchiveAction buildConfiguration = "Release" revealArchiveInOrganizer = "YES"></ArchiveAction>
</Scheme>
''' % {"b": buildable})
print("Wrote", proj)
