## Changelog

### v0.0.3 (DEV)

- image based irradiance mapping for diffuse & specular components
- single & multi-texture cubemapping
- skyboxing
- hdr float texture support
- improved control over mipmap generation
- texture buffer staging memory allocation & free optimization
- new allocation pool system available
- new id-based renderer component access, all significant llist registration is mapped now
- engine debugging for vulkan version, now uses explicitly named components in debug mode
- FIXED: pipelines conform to their render stage, this results in a single pass for n registered pipelines


### v0.0.2 (UNX)

- porting render features to vulkan
- performance improvements
- architectural improvements
- FIXED: texture atlas segmentation


### v0.0.1 (WIN)

- initial basic feature engine rip
- animation load and interpolation
- interpolation between unrelated animations
- single joint manipulation through independent animation updates
- wheel system update registration simplicity improvements
- custom shadow passes
- improved build setup
- improved time conversion syntax
- FIXED: interpolation jump when repeating looped animation
- FIXED: issues with delta time accuracy
- FIXED: dT blowout when device hits low frequencies
