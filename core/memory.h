#ifndef CORE_MEMORY_HEADER
#define CORE_MEMORY_HEADER


#include "blitter.h"


// ----------------------------------------------------------------------------------------------------
// Geometry Buffers

enum VertexBufferType
{
	VERTEX_BUFFER_TYPE_STATIC,
	VERTEX_BUFFER_TYPE_DYNAMIC,
};


class VertexBufferHeap
{
public:
	VertexBufferHeap(VkBuffer* buffer,size_t size);
	void upload(size_t offset,size_t size);
	void gpu_upload();
	void vanish();
	static void bind(u8 bfrs,size_t vofs,size_t iofs=0);

public:
	MemoryChunkResource mcr;
	void* mem;

private:
	VkBuffer* m_Buffer;
	VkBuffer m_StagingBuffer;
	VkDeviceMemory m_Memory,m_StagingMemory;
	vector<VkBufferCopy> m_CopyRegions;
};

inline VkBuffer g_VertexBuffers[2];
inline VertexBufferHeap g_VertexBufferHeap[2] = {
	VertexBufferHeap(&g_VertexBuffers[0],MEMORY_VBO_HEAP_MEMSIZE),
	VertexBufferHeap(&g_VertexBuffers[1],MEMORY_IBO_HEAP_MEMSIZE)
};


class VertexBuffer
{
public:
	void* allocate(size_t size,VertexBufferType type);
	void upload(void* vertices,size_t vsize,size_t ofs=0);
	void upload(void* vertices,size_t vsize,void* indices,size_t isize);
	void register_upload(size_t size,size_t ofs=0);
	void free();

#ifndef VKBUILD
	void bind();
#endif

public:
#ifdef VKBUILD
	MemoryRange segment;
	size_t index_offset;
#endif

private:
#ifdef VKBUILD
	u8* m_Data;
	VertexBufferType m_Type;
#else
	u32 m_VAO,m_VBO;
#endif
};


#ifdef VKBUILD
class VertexArray
{
public:

	// setup
	void register_buffer(const VertexBuffer& vb);
	void register_buffer_dynamic(const VertexBuffer& vb);
	void register_buffer_indexed(const VertexBuffer& vb);

	// update
	void bind();
	//void bind_indexed();

private:
	bool m_Instanced = false;
	size_t m_VOfs = 0,m_IOfs = 0;
	size_t m_IndexOffset = 0;
	s16 m_IndexSource = -1;
};
// TODO this is a testing solution, think about dedicated command buffer per target and bind once at creation
//		right now i'm not sure if this is performant or even possible in this case, so i'll leave this todo here
#endif


// ----------------------------------------------------------------------------------------------------
// Texture

enum TextureSourceType : u8
{
	TEXTURE_SOURCE_TYPE_UNSPECIFIED,
	TEXTURE_SOURCE_TYPE_COLOUR,
	TEXTURE_SOURCE_TYPE_IMAGE,
	TEXTURE_SOURCE_TYPE_HDR,
	TEXTURE_SOURCE_TYPE_COUNT
};

enum TextureFormat : u8
{
	TEXTURE_FORMAT_RGBA,
	TEXTURE_FORMAT_SRGB,
	TEXTURE_FORMAT_RGBu11,
	TEXTURE_FORMAT_MONOCHROME,
	TEXTURE_FORMAT_COUNT
};

enum TextureFeatures : u8
{
	TEXTURE_FEATURE_STANDARD,
	TEXTURE_FEATURE_SUPPRESS_MIPMAP_BIT = 1,
	TEXTURE_FEATURE_MANUAL_MIPMAP_BIT = 1<<1,
	TEXTURE_FEATURE_CUBEMAP_BIT = 1<<2,
};

enum TexDataType : u8
{
	TEXTURE_DATA_TYPE_UNSPECIFIED,
	TEXTURE_DATA_TYPE_U8,
	TEXTURE_DATA_TYPE_UF11,
	TEXTURE_DATA_TYPE_COUNT
};

struct TextureSource
{
	// construction
	TextureSource(vec3 c);
	TextureSource(const char* p,TextureSourceType t);
	TextureSource(const TextureSource& s);
	~TextureSource();

	// data
	union TextureSourceUnion
	{
		TextureSourceUnion() {  }
		~TextureSourceUnion() {  }
		vec3 colour;
		string path;
	} source;
	TextureSourceType type = TEXTURE_SOURCE_TYPE_UNSPECIFIED;
};

struct TexDataBuffer
{
	union TexDataPointer
	{
		u8* u8b;
		u32* uf11b;
	} buffer;
	TexDataType type = TEXTURE_DATA_TYPE_UNSPECIFIED;
};

struct TextureData
{
	// utility
	void load(vec3 colour);
	void load(const char* path);
	void load_hdr(const char* path);
	void vanish();

	// data
	TexDataBuffer data;
	u32 x = 0,y = 0;
	s32 width = 0,height = 0;
};

class Texture;

struct TextureDataTuple
{
	// utility
	void gpu_upload();

	// data
	TextureData* data;
	Texture* texture;
	TextureFormat format;
	TextureFeatures features;
	size_t data_count = 1;
	size_t mip_count = 1;

	DEBUG_NAME_DEF();
};

class Texture
{
public:
	// data
	void allocate(u32 wdt,u32 hgt,TextureFormat format DEBUG_PARAMETER_DEFAULT_DEF(string,gdname,"noname"),
				  TextureFeatures feat=TEXTURE_FEATURE_STANDARD,u8 mipcount=1);
	void register_subtexture(TextureData& data);

	// load
	static void load(Texture* texture,TextureSource source,TextureFormat format,TextureFeatures feat,
					 ThreadedQueue<TextureDataTuple>* q DEBUG_PARAMETER_DEFAULT_DEF(stringv,gdname,"noname"));
	void gpu_upload();
	void gpu_upload(TextureData* data,size_t arrsize=1,size_t mipsize=1);

#ifdef VKBUILD
	void close_upload_submissions();
	void vanish();
	void transition_texture_transfer();
	static void transition_depth_texture(VkImage buffer);
#else
	static void set_channel(u8 i);
	void bind(u8 i);
	static void unbind();

	// gl parameters
	static void set_texture_parameter_linear_mipmap();
	static void set_texture_parameter_nearest_mipmap();
	static void set_texture_parameter_linear_unfiltered();
	static void set_texture_parameter_nearest_unfiltered();
	static void set_texture_parameter_clamp_to_edge();
	static void set_texture_parameter_clamp_to_border();
	static void set_texture_parameter_repeat();
	static void set_texture_parameter_filter_bias(float bias=.0f);
	static void set_texture_parameter_border_colour(vec4 colour);
#endif

#ifdef VKBUILD
private:
	void _setup_buffer_copy(size_t& ofs,TextureData& data,size_t arr_index=0,size_t mip_index=0);
	void _generate_mipmap();
#endif

public:
	// handlers
#ifdef VKBUILD
	VkImageView image_view;
	VkSampler sampler;
#endif
	// TODO turn private or make a struct?

	// properties
	u32 width,height;
	bool allocated = false;

	// global texture data pool
	static inline MemoryPool<TextureData> TEXTURE_DATA_MEMORY_POOL
			= MemoryPool<TextureData>(TEXTURE_DATA_POOL_SIZE);

private:
	u16 m_Layercount,m_Mipcount;
#ifdef VKBUILD
	VkImage m_Texture;
	VkBuffer m_StagingBuffer;
	VkDeviceMemory m_TextureMemory,m_StagingMemory;
	TextureFormat m_Format;
	vector<VkBufferImageCopy> m_TextureCopies;
	size_t m_UploadCursor = 0;
	void* m_Data;
	bool m_MipgenAuto = true;
	bool m_UploadsActive = true;
#else
	u32 m_Memory;
#endif

	DEBUG_NAME_DEF();
};


// ----------------------------------------------------------------------------------------------------
// Font

struct Glyph
{
	vec2 scale;
	vec2 bearing;
	s64 advance;
};

struct Font
{
	// utility
	f32 estimate_wordlength(string& word,u32 offset=0);

	// data
	Rect tex[96];
	Glyph glyphs[96];
	u16 size;
};


// ----------------------------------------------------------------------------------------------------
// Dynamic Texture Atlas

struct GPUPixelBuffer
{
	// utility
	void allocate(u32 wdt,u32 hgt,TextureFormat format DEBUG_PARAMETER_DEFAULT_DEF(string,gdname,"Some Atlas"),
				  TextureFeatures feat=TEXTURE_FEATURE_STANDARD,u32 padding=0);
	static void load_texture(GPUPixelBuffer* gpb,Rect* pbc,const char* path);
	static void load_font(GPUPixelBuffer* gpb,Font* font,const char* path,u16 size);
	void gpu_upload(u8 channel=0);
	// TODO allocate & write for statically written texture atlas
	// TODO when allocating, rotation boolean can be stored in alpha by signing the float
	// TODO allow to merge deleted rects when using a dynamic texture atlas

	// data
	// texture
	Texture atlas;

	// subtexture segmentation
	ThreadedQueue<TextureData> load_requests;
	InPlaceArray<Rect> textures = InPlaceArray<Rect>(BUFFER_MAXIMUM_TEXTURE_COUNT);
	vector<Rect> memory_segments;  // FIXME rects are rational, this shouldn't be more than natural
	std::mutex mutex_memory_segments;
	ThreadSignal signal;

	// precalculation
	u32 subtex_padding = 0;
	vec2 dimensions_inv;
};


// ----------------------------------------------------------------------------------------------------
// Cubemap

// obviously component order for classical cubemap sampler upload matters in visualization. this is the order.
enum CubemapComponentChannel : u8
{
	CUBEMAP_COMPONENT_CHANNEL_POSX,
	CUBEMAP_COMPONENT_CHANNEL_NEGX,
	CUBEMAP_COMPONENT_CHANNEL_POSY,
	CUBEMAP_COMPONENT_CHANNEL_NEGY,
	CUBEMAP_COMPONENT_CHANNEL_POSZ,
	CUBEMAP_COMPONENT_CHANNEL_NEGZ,
	CUBEMAP_COMPONENT_CHANNEL_COUNT
};

// classical cubemap, texture to upload as samplerCube in shader
struct Cubemap
{
	// utility
	static void load(Cubemap* cubemap,vector<string> paths,TextureFormat format,
					 ThreadedQueue<TextureDataTuple>* q DEBUG_PARAMETER_DEFAULT_DEF(stringv,gdname,"noname"));
	void allocate(u8 mipcount=1);
	void load_colour(vec3 colour,u8 ml=0);
	void load_YUpLH(const char* path,TextureFormat fmt,u8 ml=0);
	void vanish();

	// data
	Texture cubemap;
	TextureData* data;

	// global
	// cubemap source in-directory naming
	static inline const char* COMPONENT_TEXTURE_NAMING[CUBEMAP_COMPONENT_CHANNEL_COUNT]
			= { "posx","negx","negy","posy","posz","negz" };
};


#endif
