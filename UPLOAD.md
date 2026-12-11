# Publish to GitHub

Review team attribution, student identifiers and any copyrighted material before making this repository public. Start private if unsure. Create an empty repository named `audio-spectrum-visualizer` at https://github.com/new (do not initialize with README, license or gitignore). Unzip this package, open Terminal in the extracted folder, then run:

```sh
git init -b main
git add .
git commit -m "Publish final EE211 audio spectrum visualizer project"
git remote add origin https://github.com/FaranA-9/audio-spectrum-visualizer.git
git push -u origin main
```

Authenticate using GitHub's supported credential flow if prompted. Suggested description: Three-band analog audio filter bank with ESP32-S3 real-time RGB LED visualization, LTspice simulation and MATLAB experimental validation.

Suggested topics: `esp32-s3`, `audio-visualizer`, `analog-electronics`, `active-filters`, `ltspice`, `matlab`, `hub75`, `embedded-systems`.
