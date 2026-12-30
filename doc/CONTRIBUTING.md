# Contributing to FlexPlayer

Thanks for your interest in FlexPlayer. This guide covers setting up your development environment and submitting changes.

## Development setup

### Clone the repository with its submodules

```bash
git clone --recurse-submodules https://github.com/ac169/FlexPlayer.git flexplayer
cd flexplayer
```

### Apple XCFramework

Install Xcode and XcodeGen on macOS.

```bash
# Run the iOS sample app
./flexffmpeg/main.sh install -p ios -l 'ass ffmpeg'
./generate-proj.sh
open ./examples/ios/FlexPlayerDemo.xcworkspace

# Run the macOS sample app
./flexffmpeg/main.sh install -p macos -l 'ass ffmpeg'
./generate-proj.sh
open ./examples/macos/AuraPlayer.xcworkspace

# Run the tvOS sample app
./flexffmpeg/main.sh install -p tvos -l 'ass ffmpeg'
./generate-proj.sh
open ./examples/tvos/FlexPlayerTVDemo.xcworkspace
```

### Android AAR and Aura APK

Install JDK 17, Android NDK `25.2.9519653`, CMake `3.22.1`, and Android SDK Platform 35.

```bash
# Install the native dependencies
./flexffmpeg/main.sh install -p android -l 'ass yuv ffmpeg'

# Build the FlexPlayer AAR
(cd ijkmedia/wrapper/android && ./gradlew :flexplayer:assembleRelease)

# Build the Android sample app
(cd examples/android && ./gradlew :aura:assembleDebug)
```
