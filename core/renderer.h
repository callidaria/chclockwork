#ifndef CORE_RENDERER_HEADER
#define CORE_RENDERER_HEADER

#include <numeric>
#include "gpu_interface.h"
#include "buffer.h"
#include "shader.h"


// ----------------------------------------------------------------------------------------------------
// Constants

// range & code
constexpr f32 RENDERER_POSITIONAL_DELETION_CODE = -1237.f;
constexpr u8 RENDERER_ANIMATION_INFLUENCE_RANGE = 4;

// forward buffer channels
enum ForwardBufferChannel
{
	FORWARD_BUFFER_CHANNEL_COLOUR,
	FORWARD_BUFFER_CHANNEL_DEPTH,
	FORWARD_BUFFER_CHANNEL_COUNT
};

// deferred buffer channels
enum DeferredBufferChannel
{
	DEFERRED_BUFFER_CHANNEL_COLOUR,
	DEFERRED_BUFFER_CHANNEL_POSITION,
	DEFERRED_BUFFER_CHANNEL_NORMAL,
	DEFERRED_BUFFER_CHANNEL_MATERIAL,
	DEFERRED_BUFFER_CHANNEL_EMISSION,
	DEFERRED_BUFFER_CHANNEL_DEPTH,
	DEFERRED_BUFFER_CHANNEL_COUNT
};

// location endpoint. used in data/texture segment defintion for global descriptor set
enum GlobalShaderEndpoint : u16
{
	GSE_CAMERA_TRANSFORM_LOCATION = 0,
	GSE_CSYSTEM_TRANSFORM_LOCATION,
	GSE_SPRITE_ATLAS_LOCATION,
	GSE_FONT_ATLAS_LOCATION,
	GSE_FORWARD_COLOUR_LOCATION,
	GSE_FORWARD_DEPTH_LOCATION,
	GSE_GBUFFER_COLOUR_LOCATION,
	GSE_GBUFFER_POSITION_LOCATION,
	GSE_GBUFFER_NORMAL_LOCATION,
	GSE_GBUFFER_MATERIAL_LOCATION,
	GSE_GBUFFER_EMISSION_LOCATION,
	GSE_GBUFFER_DEPTH_LOCATION,
	GSE_SHADOW_MAP_LOCATION,
	GSE_CAMERA_ATTRIBUTES_LOCATION = 40,
	GSE_LIGHTING_LOCATION,
	GSE_SHADOW_LOCATION,
};

// target ubo texture set locations
constexpr u32 TARGET_IRRADIANCE_DIFFUSE_LOCATION = 0;
constexpr u32 TARGET_IRRADIANCE_SPECULAR_LOCATION = 1;
constexpr u32 TARGET_IRRADIANCE_BRDFLUT_LOCATION = 2;

// uniform buffer set description. this defines data & texture channels in descriptor set vector
// over 4 guaranteed sets there will be 0: globals, but set 0 will be ignored when generating ubo vectors for
// batches. which means all sets in this enum are offset by -1.
// so in this enum (0) is data channel, (1) holds textures & materials & (2) signifies automatic updates.
// the last one is not implemented yet, so just ignore for now, this just shows intent.
enum UBOChannelPurpose
{
	UBO_CHANNEL_PURPOSE_DATA,
	UBO_CHANNEL_PURPOSE_TEXTURES,
	UBO_CHANNEL_PURPOSE_AUTOUPDATE
};

// definition of descriptor set location channel constants for different purposes
constexpr u16 RENDERER_JOINT_ANIMATION_LOCATION = 128;
constexpr u16 RENDERER_TEXTURE_DESCRIPTOR_CHANNELS = 8;
// TODO check dynamic endpoint setup against possible duplicate constant usage violations

// this describes the render stage, defined by render pass & framebuffer, a new pipeline will operate in
enum RenderStage
{
	RENDER_STAGE_SHADOW_PROJECTION,
	RENDER_STAGE_FORWARD_DRAW,
	RENDER_STAGE_GEOMETRY_PASS,
	RENDER_STAGE_FORWARD_CAPTURE,
	RENDER_STAGE_IRRADIANCE_DIFFUSE,
	RENDER_STAGE_IRRADIANCE_SPECULAR,

	RENDER_STAGE_DYNAMICFB_LIMIT,  // this signals end of framebuffer autoallocation
	RENDER_STAGE_RESULT_ASSEMBLY = RENDER_STAGE_DYNAMICFB_LIMIT,
	RENDER_STAGE_COUNT
};


// ----------------------------------------------------------------------------------------------------
// Render Pass Information

// conforming to RenderStage enumerator stages. will rely on correlation during construction & pipeline
// registration. must be inlined in header, global renderer construction needs this
inline RenderPass RENDER_STAGES[RENDER_STAGE_COUNT] = {

	// shadow projection
	{
		.formats = vector<GPUBufferFormat>{  },
		.depth = true
	},

	// forward draw
	{
		.formats = vector<GPUBufferFormat>{ GPU_BUFFER_FORMAT_RGBA },
		.depth = true
	},

	// geometry pass
	{
		.formats = vector<GPUBufferFormat>{
			GPU_BUFFER_FORMAT_RGBA,
			GPU_BUFFER_FORMAT_FLOAT,GPU_BUFFER_FORMAT_FLOAT,GPU_BUFFER_FORMAT_FLOAT,
			GPU_BUFFER_FORMAT_RGBA
		},
		.depth = true
	},

	// forward capture
	{
		.formats = vector<GPUBufferFormat>{ GPU_BUFFER_FORMAT_RGBA },  // FIXME ??is this float?? confused!
		.depth = true
	},

	// irradiance map diffuse processing
	{
		.formats = vector<GPUBufferFormat>{ GPU_BUFFER_FORMAT_RGBA },  // FIXME !what format is this really?
		.depth = true
	},

	// irradiance map specular processing
	{
		.formats = vector<GPUBufferFormat>{ GPU_BUFFER_FORMAT_RGBA },  // FIXME !probably float huh?
		.depth = true
	},

	// result assembly
	{
		.formats = vector<GPUBufferFormat>{ GPU_BUFFER_FORMAT_SRGB },  // FIXME for device rgb fallback
		.depth = true
	},
};


// ----------------------------------------------------------------------------------------------------
// GPU Data Structures
//
// 1:1 memory correlation between ram & vram upload.
// Those structs describe a representation of gpu data on host & can be written & uploaded directly.
//

struct Sprite
{
	vec3 offset = vec3(0);
	vec2 scale = vec2(0);
	f32 rotation = .0f;
	f32 alpha = 1.f;
	Rect pbc;
};

struct TextCharacter
{
	vec3 offset = vec3(0);
	vec2 scale = vec2(0);
	vec2 bearing = vec2(0);
	vec4 colour = vec4(1);
	Rect comp;
};

struct Vertex
{
	vec3 position;
	vec2 uv;
	vec3 normal;
	vec3 tangent;
};

struct AnimationVertex
{
	vec3 position;
	vec2 uv;
	vec3 normal;
	vec3 tangent;
	vec4 bone_index;
	vec4 bone_weight;
};


// ----------------------------------------------------------------------------------------------------
// Materials

// material channels. each component is a texture, which will be represented as their respective channel
// of functionality in lighting calculation
enum MaterialComponentChannel : u8
{
	MATERIAL_COMPONENT_CHANNEL_ALBEDO,
	MATERIAL_COMPONENT_CHANNEL_NORMAL,
	MATERIAL_COMPONENT_CHANNEL_MATERIAL,
	MATERIAL_COMPONENT_CHANNEL_EMISSION,
	MATERIAL_COMPONENT_CHANNEL_COUNT
};

// material, represented by an array of textures. autofilled by standards in renderer, when failed to specify
struct Material
{
	void load(stringv id,const char* path);
	Texture* components[MATERIAL_COMPONENT_CHANNEL_COUNT];
	static Texture* standards[MATERIAL_COMPONENT_CHANNEL_COUNT];
};


// ----------------------------------------------------------------------------------------------------
// Alignment

// enumeration of possible relative positional origins for text & sprites
enum ScreenAlignment
{
	SCREEN_ALIGN_BOTTOMLEFT,
	SCREEN_ALIGN_CENTERLEFT,
	SCREEN_ALIGN_TOPLEFT,
	SCREEN_ALIGN_BOTTOMCENTER,
	SCREEN_ALIGN_CENTER,
	SCREEN_ALIGN_TOPCENTER,
	SCREEN_ALIGN_BOTTOMRIGHT,
	SCREEN_ALIGN_CENTERRIGHT,
	SCREEN_ALIGN_TOPRIGHT,
	SCREEN_ALIGN_NEUTRAL,
};

// allows for alignment towards relative screen positions as described in ScreenAlignment
struct Alignment
{
	vec2 align(Rect geom);
	Rect border = { vec2(0),vec2(MATH_CARTESIAN_XRANGE,MATH_CARTESIAN_YRANGE) };
	ScreenAlignment alignment = SCREEN_ALIGN_NEUTRAL;
};


// ----------------------------------------------------------------------------------------------------
// Text

// text entity, but in reality it only adds necessary characters to all screen text unsorted & remembers their id
struct Text
{
	// utility
	void align();
	void load_buffer();
	u32 intersection(f32 pos);
	void vanish();

	// data
	Font* font;
	vec3 position;
	vec2 offset;
	f32 scale;
	vec2 dimensions;
	vec4 colour;
	Alignment alignment;
	string data;
	vector<size_t> buffer;

	// global
	inline static InPlaceArray<TextCharacter> characters;
};


// ----------------------------------------------------------------------------------------------------
// Meshes

// some globals for static meshes
constexpr u32 CUBEMAP_CUBE_FLOAT_STRIDE = 3;		// vec3(pos)
constexpr u32 CUBEMAP_CUBE_VERTEX_LENGTH = 3*2*6;	// triangle*triquad*sides
constexpr u32 CUBEMAP_CUBE_BUFFER_SIZE = CUBEMAP_CUBE_FLOAT_STRIDE*CUBEMAP_CUBE_VERTEX_LENGTH;

// complex triangluate shapes, requires .obj file
class Mesh
{
public:
	Mesh(const char* path);
	static Mesh SPHERE_LOWRES;
	static Mesh SPHERE;
	static Mesh CUBE;
	static Mesh APE;
	static f32 CUBEMAP_CUBE[CUBEMAP_CUBE_BUFFER_SIZE];

public:
	vector<Vertex> vertices;
};
// TODO element draw requires an element array instead of raw vertex store (also for AnimatedMesh)


// ----------------------------------------------------------------------------------------------------
// Animations

// animation key, uses a spacial target (e.g. vec3, quat) and a transition duration until this one and the next
template<typename T> struct AnimKey
{
	T key;
	f64 duration = .0;
};

// key transition lists & state for a single joint
struct AnimationJoint
{
	u16 id;
	u16 crr_position = 0;
	u16 crr_scale = 0;
	u16 crr_rotation = 0;
	vector<AnimKey<vec3>> position_keys;
	vector<AnimKey<vec3>> scaling_keys;
	vector<AnimKey<quat>> rotation_keys;
};

// animation, represented by a full duration and per-joint transition information
struct Animation
{
	vector<AnimationJoint> joints;
	f64 duration;
	f64 duration_inv;
};

// joint for animated meshes, can & should be assembled into a motion hierarchy
struct MeshJoint
{
	// utility
	void request_position(const AnimKey<vec3>& target);
	void request_scale(const AnimKey<vec3>& target);
	void request_rotation(const AnimKey<quat>& target);
	void interpolate();

	// data mapping
	string id;
#ifdef VKBUILD
	u32 uniform_location;
#else
	string uniform_location;
#endif

	// transform data manipulation
	f32 prog_position = .0f;
	f32 prog_scale = .0f;
	f32 prog_rotation = .0f;
	vec3 ct_position;
	vec3 ct_scale;
	quat ct_rotation;
	AnimKey<vec3> crr_position;
	AnimKey<vec3> crr_scale;
	AnimKey<quat> crr_rotation;
	AnimKey<vec3> target_position;
	AnimKey<vec3> target_scale;
	AnimKey<quat> target_rotation;

	// final transform
	mat4 offset;
	mat4 transform = mat4(1.f);
	mat4 local_transform = mat4(1.f);

	// tree structure
	vector<u16> children;
};
// TODO maybe instead of indices, pointers for children?

// mesh with animation info, requires .dae file (COLLADA)
class AnimatedMesh
{
public:
	AnimatedMesh(const char* path);
	void set_default_animation(u8 id,f32 tt=.0f);
	void set_animation(u8 id,f32 tt=.0f);
	MeshJoint* find_joint(const string& id);
	f64 get_progress();
	void animate();
	void update();

private:
	void _rc_transform_interpolation(MeshJoint& joint,mat4& parent_transform);

public:
	vector<AnimationVertex> vertices;
	vector<MeshJoint> joints;
	vector<mat4> recursive_transforms;
	vector<Animation> animations;
	u16 current_animation = 0;

private:
	u16 m_StandardAnimation = 0;
	f32 m_StandardTransitionTime = .0f;
	f32 m_AnimationTransitionTime = .0f;
	f64 m_Progress = .0;
};
// TODO do not load this into it's own animation mesh, rather than extract animations and attach to mesh later
//		then again this can be done later, the related mesh probably will always be attached (weighing)


// ----------------------------------------------------------------------------------------------------
// Uniform Buffer Object

// tuple, combining necessary information to store an attachment request during _gpu_upload()
struct TextureAttachment
{
	DescriptorSetMemory* ubo;
	Texture* texture;
	u16 location;
};

// abstracts the descriptor set memory vectors, that are generated during load.
// effortlessly interprets data & texture attachments into their respective descriptor sets & handles update ops
struct UniformBufferObject
{
	// utility
	// setup
	void create(ShaderPipeline* shader);
	void bind();

	// update
	void update();
	void auto_update();

	// attachments
	void attach_memory(u16 location,void* data);
	void attach_texture(u16 location,Texture* texture);
	void attach_material(Material* material);

	// data
	vector<DescriptorSetMemory> dsets;
	ShaderUniformUpload uniform;
};


// ----------------------------------------------------------------------------------------------------
// Batches

// non memory critical draw information per registered object
struct GeometryTuple
{
	UniformBufferObject ubo;
	void* pcm;
	size_t offset;
	size_t vertex_count;
};

// for geometry with different data components per objects, that should nevertheless be loaded & unloaded
// at the same time. also because that load happens for an entire geometry buffer the vertex memory for all
// registered geometry is guaranteed to be relatively local.
// that does not diminish the fact, that !every! registered object will result in it's !!own draw call!!.
struct GeometryBatch
{
	// utility
	void assemble(ShaderPipeline* sp,size_t obj_capacity);
	GeometryTuple* add_geometry(Mesh& mesh);
	GeometryTuple* add_geometry(AnimatedMesh& mesh);
	GeometryTuple* add_geometry(void* verts,size_t vsize,size_t ssize);
	void load();
	void update();
	void render();
	void render(ShaderPipeline* pipeline);
	void vanish();

	// data
	VertexArray vao;
	VertexBuffer vbo;
	ShaderPipeline* shader;
	GeometryTuple* objects;
	vector<AnimatedMesh*> anim_meshes;
	vector<f32> geometry;
	//vector<u32> elements;
	u32 geometry_cursor = 0;
	//u32 element_cursor = 0;
	u32 offset_cursor = 0;
	size_t count = 0,capacity;
	string rkey;
	RenderStage rstage;
};
// TODO utilize an element buffer later, careful when restructuring! anim geometry is straightforward though
// FIXME question: why should the geometry buffer info stay in memory after calling load()?
// FIXME cross-loading animations & static meshes into one geometry batch is nonsensical, due to the missing
//		overlap in shader pipeline setup & demands. this can be ripped apart into two difference batch types

// this allows for a single, static object to be loaded, but it can be duplicated many times within a single
// draw call. the per-instance memory pointer can be acquired through imem, which is preallocated through the
// load call, when maximum amount of particles is defined.
struct ParticleBatch
{
	// utility
	void load(Mesh& mesh,u32 particles,size_t isize);
	void load(void* verts,size_t vsize,size_t ssize,u32 particles,size_t isize);
	void update_uniform();
	void update_instances();
	void render();
	void render(ShaderPipeline* pipeline);
	void vanish();

	// data
	VertexArray vao;
	VertexBuffer vbo;
	VertexBuffer ibo;
	ShaderPipeline* shader;
	vector<f32> geometry;
	void* imem;
	UniformBufferObject ubo;
	void* pcm;
	size_t ibo_data_size;
	u32 vertex_count;
	u32 active_particles = 0;
	string rkey;
	RenderStage rstage;
};

// combines previously registered geometry batch with alternate shadow shader, appropriate for geometry
struct ShadowGeometryBatch
{
	void render();
	GeometryBatch* batch;
	ShaderPipeline* shader;
};

// combines previously registered particle batch with alternate shadow shader, appropriate for particles
struct ShadowParticleBatch
{
	void render();
	ParticleBatch* batch;
	ShaderPipeline* shader;
};


// ----------------------------------------------------------------------------------------------------
// Renderer

// global render system
class Renderer
{
public:
	Renderer();
	void precalculate();
	void update();
	void vanish();

	// sprite
	Rect* register_sprite_texture(const char* path);
	Sprite* register_sprite(Rect* texture,vec3 position,vec2 size,f32 rotation=.0f,
							f32 alpha=1.f,Alignment alignment={});
	void assign_sprite_texture(Sprite* sprite,Rect* texture);
	void delete_sprite_texture(Rect* texture);
	static void delete_sprite(Sprite* sprite);

	// text
	Font* register_font(const char* path,u16 size);
	lptr<Text> write_text(Font* font,string data,vec3 position,f32 scale,vec4 colour=vec4(1),Alignment align={});
	void delete_text(lptr<Text> text);

	// textures
	Texture* register_texture(stringv id,vec3 colour,TextureFormat format=TEXTURE_FORMAT_RGBA);
	Texture* register_texture(stringv id,const char* path,TextureFormat format=TEXTURE_FORMAT_RGBA,
							  TextureFeatures feat=TEXTURE_FEATURE_STANDARD);
	Material* register_material(stringv id,const char* path);
	Cubemap* register_cubemap_classical(stringv id,const char* path,TextureFormat=TEXTURE_FORMAT_RGBA);
	Cubemap* register_cubemap_classical(stringv id,vector<string>& path,TextureFormat=TEXTURE_FORMAT_RGBA);
	Texture* register_cubemap_hdr(stringv id,const char* path);

	// scene
	ShaderPipeline* register_pipeline(stringv id,const char* vs,const char* fs,TargetResolution tr,
										   RenderStage rs,u32 feat);
	GeometryBatch* register_geometry_batch(stringv id,ShaderPipeline* pipeline,size_t size);
	ParticleBatch* register_particle_batch(stringv id,ShaderPipeline* pipeline);
	GeometryBatch* register_deferred_geometry_batch(stringv id,size_t size);
	GeometryBatch* register_deferred_geometry_batch(stringv id,ShaderPipeline* pipeline,size_t size);
	ParticleBatch* register_deferred_particle_batch(stringv id,ShaderPipeline* pipeline);

	// shadow projection
	void register_shadow_batch(GeometryBatch* b);
	void register_shadow_batch(GeometryBatch* b,ShaderPipeline* pipeline);
	void register_shadow_batch(ParticleBatch* b,ShaderPipeline* pipeline);

	// lighting
	SunLight* add_sunlight(vec3 position,vec3 colour,f32 intensity,bool shadow_source=false);
	PointLight* add_pointlight(vec3 position,vec3 colour,f32 intensity,f32 constant,f32 linear,f32 quadratic);
	void add_shadow_source(vec3 position);
	void set_irradiance_map(Cubemap* imd,Cubemap* ims);
	void capture_irradiance_map(vec3 position,u8 mipcount);

	// animation
	void animate(AnimatedMesh* mesh);

	// unload overloading
	void unload(GeometryBatch* e);
	void unload(ParticleBatch* e);
	void unload(ShaderPipeline* e);

private:
	// pipeline steps
	void _update_sprites();
	void _update_text();
	void _update_target();
	void _update_uniforms();
	void _gpu_upload();

private:
	// buffers
	VertexBuffer m_SpriteVertexBuffer;
	VertexBuffer m_SpriteInstanceBuffer;
	VertexBuffer m_TextInstanceBuffer;
	VertexBuffer m_TargetVertexBuffer;

	// vertex arrays
	VertexArray m_SpriteVertexArray;
	VertexArray m_TextVertexArray;
	VertexArray m_TargetVertexArray;

	// targets
	vector<Framebuffer> m_ResultBuffers;
	Framebuffer m_Framebuffers[RENDER_STAGE_DYNAMICFB_LIMIT];

	// textures
	GPUPixelBuffer m_GPUSpriteTextures;
	GPUPixelBuffer m_GPUFontTextures;

	// mesh textures
	Registry<string,Texture> m_MeshTextures = Registry<string,Texture>(RENDERER_MAXIMUM_TEXTURE_COUNT);
	Registry<string,Material> m_Materials = Registry<string,Material>(RENDERER_MAXIMUM_MATERIAL_COUNT);
	Registry<string,Cubemap> m_Cubemaps = Registry<string,Cubemap>(RENDERER_MAXIMUM_CUBEMAP_COUNT);
	ThreadedQueue<TextureDataTuple> m_TextureUploadQueue;
	ThreadedQueue<Texture*> m_TextureStagingFreeQueue[GPU_BUFFER_COUNT];
	list<TextureAttachment> m_TextureAttachmentRequests;

	// sprites
	InPlaceArray<Sprite> m_Sprites;
	DescriptorSetMemory m_GlobalUBO;
	UniformBufferObject m_TargetUBO,m_SpriteUBO,m_TextUBO;

	// text
	InPlaceArray<Font> m_Fonts = InPlaceArray<Font>(RENDERER_MAXIMUM_FONT_COUNT);
	list<Text> m_Texts;
	// TODO maybe convert some of those lists to maps, so the cross script interaction & performance is enhanced.
	//		generally get rid of the linked lists?

	// animation
	vector<AnimatedMesh*> m_AnimatingMeshes;

	// pipelines
	map<string,ShaderPipeline> m_ShaderPipelines;
	ShaderPipeline* m_SpritePipeline;
	ShaderPipeline* m_TextPipeline;
	ShaderPipeline* m_TargetPipeline;
	ShaderPipeline* m_GeometryPassPipeline;
	ShaderPipeline* m_ShadowPassPipeline;
#ifdef DEBUG
	ShaderPipeline* m_IBLDiffusePipeline;
	ShaderPipeline* m_IBLSpecularPipeline;
#endif

	// batches
	Registry<string,GeometryBatch> m_GeometryBatches
			= Registry<string,GeometryBatch>(FORWARD_GEOMETRY_BATCH_COUNT);
	Registry<string,ParticleBatch> m_ParticleBatches
			= Registry<string,ParticleBatch>(FORWARD_PARTICLE_BATCH_COUNT);
	Registry<string,GeometryBatch> m_DeferredGeometryBatches
			= Registry<string,GeometryBatch>(DEFERRED_GEOMETRY_BATCH_COUNT);
	Registry<string,ParticleBatch> m_DeferredParticleBatches
			= Registry<string,ParticleBatch>(DEFERRED_PARTICLE_BATCH_COUNT);

	// uniform buffer
	DescriptorSetMemory m_GlobalDescriptorSet;
	UniformBufferMemory m_UBufferMem;
	size_t m_GlobalSetOffset;

	// lighting
	Camera3D m_ShadowProjection;
	list<ShadowGeometryBatch> m_ShadowGeometryBatches;
	list<ShadowParticleBatch> m_ShadowParticleBatches;
	// TODO this will be setup with lights in the future, just to test for now
	// TODO those batch reference structures might also be better off in a registry

	// irradiance mapping
	Texture* m_BrdfLUT;

	// access control
	friend struct UniformBufferObject;
};

inline Renderer g_Renderer = Renderer();


#endif
