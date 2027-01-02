#ifndef CORE_BASE_HEADER
#define CORE_BASE_HEADER


// system definition
#if INTPTR_MAX == INT64_MAX
#define __SYSTEM_64BIT
#else
#define __SYSTEM_32BIT
#endif


// basics
#include <sys/stat.h>
#include <iostream>
#include <fstream>
#include <string>
#include <sstream>
#include <vector>
#include <list>
#include <queue>
#include <set>
#include <unordered_map>
#include <regex>
#include <chrono>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <filesystem>

// graphics
#ifdef VKBUILD
#include <vulkan/vulkan.h>
#else
#include <GL/glew.h>
#endif

// handler
#ifdef _WIN32
#define SDL_MAIN_HANDLED
#include <SDL2/SDL_main.h>
#endif
#include <SDL2/SDL.h>
#ifdef VKBUILD
#include <SDL2/SDL_vulkan.h>
#else
#include <SDL2/SDL_opengl.h>
#endif

// math
#ifdef VKBUILD
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#endif
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/glm.hpp>
#include <glm/gtx/quaternion.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtc/packing.hpp>

// texture
#ifndef STBI_INCLUDE_STB_IMAGE_H
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STB_IMAGE_WRITE_STATIC
#include "include/stb_image.h"
#include "include/stb_image_write.h"
#endif

// geometry
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>

// font
#include <ft2build.h>
#include FT_FREETYPE_H


// ----------------------------------------------------------------------------------------------------
// Basetype Definitions to N64 Standard
// unsigned data
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;

// signed integers
typedef int8_t s8;
typedef int16_t s16;
typedef int32_t s32;
typedef int64_t s64;

// floating points
typedef float f32;
typedef double f64;

// vectors
typedef glm::vec2 vec2;
typedef glm::vec3 vec3;
typedef glm::vec4 vec4;
typedef glm::quat quat;
typedef glm::mat2 mat2;
typedef glm::mat3 mat3;
typedef glm::mat4 mat4;

// basic magic
typedef std::string string;
typedef std::string_view stringv;
typedef std::thread thread;
/*
#define clock std::chrono::steady_clock
#define time std::chrono::steady_clock::time_point
*/
// TODO after the horrible cpr has been expelled from the build this can and should be used again!
template<typename T> using vector = std::vector<T>;
template<typename T> using list = std::list<T>;
template<typename T> using queue = std::queue<T>;
template<typename T> using set = std::set<T>;
template<typename T,typename U> using map = std::unordered_map<T,U>;
template<typename T> using lptr = typename std::list<T>::iterator;


// typeswitches
#ifdef VKBUILD
typedef VkFormat __texture_format;
typedef VkImageView __fbuffer_component;
#else
typedef s32 __texture_format;
typedef u32 __fbuffer_component;
#endif


// constants
// engine info
#define ENGINE_TITLE "C. Hanson's Counter-Clockwork"
constexpr u16 ENGINE_MAJOR_V = 0;
constexpr u16 ENGINE_MINOR_V = 0;
constexpr u16 ENGINE_PATCH_V = 2;

// basic math
constexpr f32 MATH_CARTESIAN_XRANGE = 1280.f;
constexpr f32 MATH_CARTESIAN_YRANGE = 720.f;
constexpr f32 MATH_CARTESIAN_XRANGE_INV = 1.f/MATH_CARTESIAN_XRANGE;
constexpr f32 MATH_CARTESIAN_YRANGE_INV = 1.f/MATH_CARTESIAN_YRANGE;
constexpr f32 MATH_CENTER_X = MATH_CARTESIAN_XRANGE*.5f;
constexpr f32 MATH_CENTER_Y = MATH_CARTESIAN_YRANGE*.5f;
constexpr f64 MATH_PI = 3.141592653;
constexpr f64 MATH_E = 2.7182818284;
constexpr f64 MATH_CONVERSION_MS_S = 1/1000.;
constexpr f64 MATH_FRAMERATE_60Hz = 1/60.;
constexpr f64 MATH_FRAMERATE_30Hz = 1/30.;
constexpr f64 MATH_FRAMERATE_15Hz = 1/15.;

// spacial definition
constexpr vec3 COORDINATE_SYSTEM_ORIENTATION = vec3(0,0,1);

// memory layout based on build target
#ifdef __SYSTEM_64BIT
typedef u64 __system_word;
constexpr u8 MEM_SHIFT = 6;
#else
typedef u32 __system_word;
constexpr u8 MEM_SHIFT = 5;
#endif
constexpr u8 MEM_WIDTH = sizeof(__system_word)*8;
constexpr __system_word MEM_MASK = MEM_WIDTH-1;

// gpu constants
constexpr u8 GPU_GUARANTEED_PCU_MEMSIZE = 128;
constexpr u8 GPU_GUARANTEED_SET_COUNT = 4;
constexpr u8 GPU_GUARANTEED_UNIFORM_COUNT = 90;
constexpr u16 GPU_GUARANTEED_SAMPLER_COUNT = 256;

// default texture colour
constexpr vec3 TEXTURE_DEFAULT_COLOUR =
#ifdef DEBUG
vec3(0,0,1);
#else
vec3(0);
#endif

// default cubemap colour
constexpr vec3 CUBEMAP_DEFAULT_COLOUR =
#ifdef DEBUG
vec3(.1f);
#else
vec3(0);
#endif


// ----------------------------------------------------------------------------------------------------
// Utility

// time
inline f64 calculate_delta_time_s(std::chrono::steady_clock::time_point& t)
{
	return std::chrono::duration<f64>(std::chrono::steady_clock::now()-t).count();
}
inline f64 calculate_delta_time_ms(std::chrono::steady_clock::time_point& t)
{
	return std::chrono::duration<f64,std::milli>(std::chrono::steady_clock::now()-t).count();
}

// system utility
bool check_file_exists(const char* path);
void split_words(vector<string>& words,string& line);


// ----------------------------------------------------------------------------------------------------
// Logger
#ifdef DEBUG

// text colour
constexpr const char* LOG_WHITE = "\e[1;30m";
constexpr const char* LOG_RED = "\e[1;31m";
constexpr const char* LOG_GREEN = "\e[0;32m";
constexpr const char* LOG_YELLOW = "\e[1;33m";
constexpr const char* LOG_BLUE = "\e[1;34m";
constexpr const char* LOG_PURPLE = "\e[0;35m";
constexpr const char* LOG_CYAN = "\e[0;36m";
constexpr const char* LOG_GREY = "\e[0;90m";
constexpr const char* LOG_CLEAR = "\e[0;39m";

// time records
constexpr f64 LOG_FPS_ALERT = 16.6;
constexpr const char* LOG_TIMING[] = { LOG_GREY,LOG_YELLOW,LOG_RED };
inline std::chrono::steady_clock::time_point log_delta = std::chrono::steady_clock::now();
static inline void reset_timestamp() { log_delta = std::chrono::steady_clock::now(); }
static inline void produce_timestamp(bool padding=true)
{
	f64 delta = calculate_delta_time_ms(log_delta);
	printf("%s",LOG_TIMING[(u8)std::min(delta/LOG_FPS_ALERT,2.)]);
	printf((padding) ? "%12fms%s" : "%fms%s\n",delta,LOG_CLEAR);
	reset_timestamp();
}

// logger features basic
#define COMM_AWT(...) reset_timestamp(),printf(__VA_ARGS__),printf("... ");
#define COMM_CNF() printf("%sdone%s in ",LOG_GREEN,LOG_GREY),produce_timestamp(false);
#define COMM_MSG(col,...) produce_timestamp(),printf(" | %s",col),printf(__VA_ARGS__),printf("%s\n",LOG_CLEAR);
#define COMM_FRG(col,...) printf("%s",col),printf(__VA_ARGS__),printf("%s",LOG_CLEAR);
#define COMM_LOG(...) COMM_MSG(LOG_WHITE,__VA_ARGS__);
#define COMM_SCC(...) COMM_MSG(LOG_GREEN,__VA_ARGS__);
#define COMM_ERR(...) printf("%serror: ",LOG_RED),printf(__VA_ARGS__),printf("%s\n",LOG_CLEAR);

// logger features conditional
#define COMM_MSG_COND(cnd,col,...) if (cnd) { COMM_MSG(col,__VA_ARGS__); }
#define COMM_LOG_COND(cnd,...) if (cnd) { COMM_LOG(__VA_ARGS__); }
#define COMM_SCC_COND(cnd,...) if (cnd) { COMM_SCC(__VA_ARGS__); }
#define COMM_ERR_COND(cnd,...) if (cnd) { COMM_ERR(__VA_ARGS__); }
#define COMM_MSG_FALLBACK(col,...) else { COMM_MSG(col,__VA_ARGS__); }
#define COMM_LOG_FALLBACK(...) else { COMM_LOG(__VA_ARGS__); }
#define COMM_SCC_FALLBACK(...) else { COMM_SCC(__VA_ARGS__); }
#define COMM_ERR_FALLBACK(...) else { COMM_ERR(__VA_ARGS__); }
// TODO colouring is entirely different on windows and mac, this needs to be ported towards lower systems
// FIXME when multithreading this system does not print all comms on some architectures, rather strange

// runtime profiler
constexpr u16 PROFILER_FRAMES_RELEVANT_AVERAGE = 300;
struct RuntimeProfilerData
{
	const char* name;
	std::chrono::steady_clock::time_point last;
	f64 measurements[PROFILER_FRAMES_RELEVANT_AVERAGE] = { 0 };
	u16 head = 0;
};
static inline void profiler_tick(RuntimeProfilerData* data)
{
	data->measurements[data->head] = calculate_delta_time_ms(data->last);
	data->head = (data->head+1)%PROFILER_FRAMES_RELEVANT_AVERAGE;
	data->last = std::chrono::steady_clock::now();
}
static inline f64 profiler_average(RuntimeProfilerData* data)
{
	f64 sum = .0;
	for (u16 i=0;i<PROFILER_FRAMES_RELEVANT_AVERAGE;i++) sum += data->measurements[i];
	return sum/PROFILER_FRAMES_RELEVANT_AVERAGE;
}
// TODO display all profiler steps in a debug-only wheel function... essentially write profiler for debug mode!

// runtime profiler features
#define PROF_CRT(nom) { .name = nom };
#define PROF_STA(d) d.last = std::chrono::steady_clock::now();
#define PROF_STP(d) profiler_tick(&d);
#define PROF_SHW(d) printf("%sprofiler: %12fms | %s%s\n",LOG_BLUE,profiler_average(&d),d.name,LOG_CLEAR);

// debug compile exclusive parameter pass & data definition
#define DEBUG_ATTRIBUTE_DEF(t,n) t n
#define DEBUG_PARAMETER_DEF(t,n) ,t n
#define DEBUG_PARAMETER_DEFAULT_DEF(t,n,v) ,t n=v
#define DEBUG_PARAMETER(n) ,n

// debug & gpu object naming
#define DEBUG_NAME_DEF() string DEBUG_NAME = "noname"
#define DBG_NAME(s,n) (s).DEBUG_NAME = n
#define GPU_NAME(obj,n) g_GPU.objname(obj,((string)n).c_str());

#else

// nulldefinition for release build
#define COMM_AWT(...)
#define COMM_CNF()
#define COMM_MSG(col,...)
#define COMM_FRG(...)
#define COMM_LOG(...)
#define COMM_SCC(...)
#define COMM_ERR(...)
#define COMM_MSG_COND(cnd,col,...)
#define COMM_LOG_COND(cnd,...)
#define COMM_SCC_COND(cnd,...)
#define COMM_ERR_COND(cnd,...)
#define COMM_MSG_FALLBACK(col,...)
#define COMM_LOG_FALLBACK(...)
#define COMM_SCC_FALLBACK(...)
#define COMM_ERR_FALLBACK(...)
#define PROF_CRT(nom)
#define PROF_STA(d)
#define PROF_STP(d)
#define PROF_SHW(d)
#define DEBUG_ATTRIBUTE_DEF(t,n)
#define DEBUG_PARAMETER_DEF(t,n)
#define DEBUG_PARAMETER_DEFAULT_DEF(t,n,v)
#define DEBUG_PARAMETER(n)
#define DEBUG_NAME_DEF()
#define DBG_NAME(s,n)
#define GPU_NAME(obj,n)

#endif


// ----------------------------------------------------------------------------------------------------
// Utility

bool check_file_exists(const char* path);
u8* read_file_binary(const char* path,u32& buffer_size);
void split_words(vector<string>& words,string& line);


// ----------------------------------------------------------------------------------------------------
// Math

// math
static inline u32 wrap_next(u32 x,u32 n) { x++;return x*(x<n); }
static inline f32 fast_exp2(f32 x) { return 1.f/(1.f+x+.48f*x*x); }
static inline f32 fast_exp3(f32 x) { return 1.f/(1.f+x+.48f*x*x+.235f*x*x*x); }
static inline f32 angular_relationship(vec2 a,vec2 b) { return atan2(a.x*b.y-a.y*b.x,a.x*b.x+a.y*b.y); }
static inline vec3 halfway(vec3 a,vec3 b) { return (a+b)*.5f; }

// matrix math
static inline void decompose(const mat4& m,vec3& p,vec3& s,quat& r)
{
	p = m[3];
	s = vec3(glm::length(m[0]),glm::length(m[1]),glm::length(m[2]));
	mat3 __Rotation = mat3(vec3(m[0])/s.x,vec3(m[1])/s.y,vec3(m[2])/s.z);
	r = glm::quat_cast(__Rotation);
}

// assimp conversion
static inline vec2 to_vec2(aiVector3D& v) { return vec2(v.x,v.y); }
static inline vec3 to_vec3(aiVector3D& v) { return vec3(v.x,v.y,v.z); }
static inline quat to_quat(aiQuaternion& q) { return quat(q.w,q.x,q.y,q.z); }
static inline mat4 to_mat4(aiMatrix4x4& m) { return glm::transpose(glm::make_mat4(&m.a1)); }
// TODO this can be done way smoother


// ----------------------------------------------------------------------------------------------------
// Boolean Clusters

class BitwiseWords
{
public:
	BitwiseWords() {  }
	BitwiseWords(size_t s);
	BitwiseWords(const BitwiseWords& o);

	inline bool operator[](size_t i) { return (*(m_Data+(i>>MEM_SHIFT))>>(i&MEM_MASK))&(__system_word)1; }
	inline void set(size_t i) { *(m_Data+(i>>MEM_SHIFT))|=(__system_word)1<<(i&MEM_MASK); }
	inline void unset(size_t i) { *(m_Data+(i>>MEM_SHIFT))&=~((__system_word)1<<(i&MEM_MASK)); }
	inline void reset() { memset(m_Data,0,m_Size*sizeof(__system_word)); }
	inline void vanish() { free(m_Data); };

public:

private:
	size_t m_Size;
	__system_word* m_Data;
};
// FIXME especially with the copy, this might lead to many minor allocations, which is bad for performance


// ----------------------------------------------------------------------------------------------------
// Segmentless Datastructure

template<typename T> class InPlaceArray
{
public:
	InPlaceArray() {  }
	InPlaceArray(u16 size)
#ifdef DEBUG
		: m_Size(size),m_StrideInv(1.f/sizeof(T))
#endif
	{
		mem = (T*)malloc(size*sizeof(T));
		m_Alloc = true;
	}
	~InPlaceArray() { if (m_Alloc) free(mem); }

	/**
	 *	get pointer to next free memory slot without segmentation and extensive range extensions
	 *	\returns index of optimal free memory slot
	 *	\note !WARNING! this requires manual construction after acquisition for non-trivial datastructures
	 */
	inline size_t next_free()
	{
		if (m_Overwrites.size())
		{
			size_t out = m_Overwrites.front();
			m_Overwrites.pop();
			return out;
		}
		COMM_ERR_COND(m_Size!=-1&&m_Size<active_range+1,
					  "data registration violates maximum range, consider adjusting the creation constant");
		return active_range++;
	}

	/**
	 *	remove by element pointer
	 *	\param e: element pointer
	 *	\param val: neutralizing value for removed data
	 */
	inline void free_element(T e,T val)
	{
		free_element((e-mem)*m_StrideInv,val);
	}

	/**
	 *	mark free & neutralize memory at given memory position
	 *	\param i: index of released element
	 *	\param val: neutralizing value for removed data
	 */
	inline void free_element(size_t i,T val)
	{
		COMM_ERR_COND(i>=m_Size,"trying to remove an element from in place array, outside it's allocated range");
		mem[i] = val;
		if (i==active_range-1) active_range--;
		else m_Overwrites.push(i);
	}

public:
	T* mem;
	size_t active_range = 0;

private:
	queue<size_t> m_Overwrites;
	bool m_Alloc = false;
	f32 m_StrideInv;
	s32 m_Size = -1;
};


// ----------------------------------------------------------------------------------------------------
// Allocationless Malloc

struct MemoryRange
{
	inline size_t end() { return offset+range; }
	size_t offset = 0;
	size_t range = 0;
};

class MemoryChunkResource
{
public:
	void allocate(size_t size);
	size_t acquire_memory_segment(size_t size);
	size_t acquire_memory_segment_aligned(size_t size);
	void free_memory_segment(MemoryRange seg);

private:
	vector<MemoryRange> m_MemorySegments;
	size_t m_FullSize;
};


// ----------------------------------------------------------------------------------------------------
// Memory Pool

template<typename T> class MemoryPool
{
public:

	/**
	 *	allocate memory pool & setup available ranges
	 *	\param size: pool allocation size
	 */
	inline MemoryPool(size_t size)
	{
		m_MEM = (T*)malloc(size*sizeof(T));
		m_MCR.allocate(size);
	}

	/**
	 *	free pool memory
	 */
	inline ~MemoryPool()
	{
		COMM_MSG(LOG_CYAN,"[EOP] destruction of memory pool");
		free(m_MEM);
	}

	/**
	 *	gain pointer to free preallocated memory from pool. this operation is thread safe
	 *	\param count: (default 1) will be array size, when target pointer represents an array
	 *	\returns pointer to default initialized memory from pool
	 */
	inline T* acquire_memory(size_t count=1)
	{
		m_Mutex.lock();
		size_t __Offset = m_MCR.acquire_memory_segment(count);
		T* __Out = m_MEM+__Offset;
		m_LUT[__Out] = count;
		m_Mutex.unlock();
		for (size_t i=0;i<count;i++) __Out[i] = T{  };
		return __Out;
	}

	/**
	 *	release pool memory after usage. this operation is thread safe
	 *	\param pointer to pool memory, same as acquired from acquire_memory()
	 */
	inline void free_memory(T* mem)
	{
		m_Mutex.lock();
		m_MCR.free_memory_segment(MemoryRange{ (size_t)(mem-m_MEM),m_LUT[mem] });
		m_LUT.erase(mem);
		m_Mutex.unlock();
	}

private:
	MemoryChunkResource m_MCR;
	T* m_MEM;
	map<T*,size_t> m_LUT;
	std::mutex m_Mutex;
};


// ----------------------------------------------------------------------------------------------------
// Findable Registry Entries with Constant Pointers

template<typename K,typename T> class Registry
{
public:

	/**
	 *	TODO
	 */
	inline Registry(size_t size)
	{
		m_MEM = new T[size];
		m_ActiveMemory.reserve(size);
		m_LUT.reserve(size);
		m_MemorySignature = BitwiseWords(size);
	}

	/**
	 *	TODO
	 */
	inline ~Registry()
	{
		COMM_MSG(LOG_CYAN,"[EOP] destruction of registry");
		delete[] m_MEM;
		m_MemorySignature.vanish();
	}

	/**
	 *	TODO
	 */
	inline T* entry(K key,T val=T())
	{
		// TODO check key overlap & one-too-many value insertions (in debug only)
		mutex.lock();
		size_t i = 0;
		while (m_MemorySignature[i]) i++;
		T* __Memory = m_MEM+i;
		m_ActiveMemory.push_back(__Memory);
		m_LUT[key] = __Memory;
		m_MemorySignature.set(i);
		*__Memory = val;
		mutex.unlock();
		return __Memory;
	}

	/**
	 *	TODO
	 */
	inline T* remove(K key)
	{
		mutex.lock();
		T* __Ptr = m_LUT[key];
		size_t __Index = __Ptr-m_MEM;
		size_t i = 0;
		while (m_ActiveMemory[i]!=__Ptr) i++;
		m_ActiveMemory[i] = m_ActiveMemory[m_ActiveMemory.size()-1];
		m_ActiveMemory.pop_back();
		m_LUT.erase(key);
		m_MemorySignature.unset(__Index);
		mutex.unlock();
		return __Ptr;
	}

	// overloading
	// access
	inline T* operator[](K key) { return m_LUT[key]; }

	// iteration
	inline typename vector<T*>::iterator begin() { return m_ActiveMemory.begin(); }
	inline typename vector<T*>::iterator end() { return m_ActiveMemory.end(); }

private:
	T* m_MEM;
	map<K,T*> m_LUT;
	vector<T*> m_ActiveMemory;
	BitwiseWords m_MemorySignature;
	std::mutex mutex;
};
// TODO actually improve engine memory management, so this stops being such an amateur hour trash fire
//		this registry architecture allows for a single memory heap allocation, the registries are feeding from


// ----------------------------------------------------------------------------------------------------
// Common Thread Signaling Structure

struct ThreadSignal
{
	// utility
	void wait();
	inline void stall() { semaphore++; }
	void proceed(bool force=false);
	void exit();

	// data
#ifdef DEBUG
	const char* name;
#endif
	std::mutex mutex;
	std::condition_variable cv;
	s8 semaphore = 0;
	bool running = true;
};


// ----------------------------------------------------------------------------------------------------
// Multithreaded Queue

template<typename T> struct ThreadedQueue
{
	// utility
	/**
	 *	execute a thread safe queue push, based on mutex in this structure
	 *	\param val: value to push as a copy
	 */
	inline void push(T val)
	{
		mut.lock();
		tqueue.push(val);
		mut.unlock();
	}

	// data
	queue<T> tqueue;
	std::mutex mut;
};


// ----------------------------------------------------------------------------------------------------
// Geometry Definition

struct Rect
{
	// utility
	bool intersects(vec2 point);
	bool intersects(const Rect& r);
	bool contains(const Rect& r);

	// data
	vec2 position = vec2(0);
	vec2 extent = vec2(0);
};


// ----------------------------------------------------------------------------------------------------
// Thematic Matrix Math

struct Transform3D
{
	// utility
	void transform(vec3 p,f32 s,vec3 r);
	void transform(vec3 p,vec3 s,vec3 r);
	void transform(vec3 p,f32 s,vec3 r,vec3 a);
	void transform(vec3 p,vec3 s,vec3 r,vec3 a);
	void translate(vec3 p);
	void scale(f32 s);
	void scale(vec3 s);
	void scale(f32 s,vec3 a,vec3 r);
	void scale(vec3 s,vec3 a,vec3 r);
	void rotate_x(f32 x);
	void rotate_y(f32 y);
	void rotate_z(f32 z);
	void rotate(vec3 r);
	void rotate(vec3 r,vec3 a);
	void reset();
	vec3 position();

	// data
	mat4 model = mat4(1.f);
};


class CoordinateSystem2D
{
public:
	CoordinateSystem2D(f32 xaxis,f32 yaxis);

public:
	mat4 view;
	mat4 proj;
};

inline CoordinateSystem2D g_CoordinateSystem = CoordinateSystem2D(MATH_CARTESIAN_XRANGE,MATH_CARTESIAN_YRANGE);


class Camera3D
{
public:
	Camera3D() {  }
	Camera3D(vec3 tgt,f32 dist,f32 p,f32 y,f32 w,f32 h,f32 ifov,f32 f=10000.f);
	Camera3D(vec3 tgt,f32 dist,f32 p,f32 y,u32 w,u32 h,f32 f=10000.f);
	Camera3D(vec3 tgt,vec3 p,u32 w,u32 h,f32 f=10000.f);
	void update();
	void force_position();
	void project();
	void orthographics();

	// camera action
	void roll(f32 r);

public:
	// camera matrices
	mat4 view;
	mat4 proj;

	// attributes
	vec3 position;
	vec3 target;
	vec3 up = COORDINATE_SYSTEM_ORIENTATION;
	f32 distance;
	f32 pitch;
	f32 yaw;
	f32 fov;
	f32 near = .1f;
	f32 far;
	u32 width;
	u32 height;

private:
	f32 m_Ratio;
};


class CameraCube
{
public:
	CameraCube() {  }
	CameraCube(vec3 pos,f32 f=10000.f);
	void update();
	void project();

public:
	// camera matrices
	mat4 view[6];
	mat4 proj;

	// attributes
	vec3 position;
	f32 far;
};


// ----------------------------------------------------------------------------------------------------
// Physics Utility Section

class TargetMomentumSnap
{
public:
	TargetMomentumSnap(f32 t);
	void update(vec3& pos,f32 dt);

public:
	vec3 target = vec3(0);
	vec3 momentum = vec3(0);

private:
	f32 m_Omega;
};


// ----------------------------------------------------------------------------------------------------
// Vulkan Requirement Globals

#ifdef VKBUILD

// required extensions
inline vector<const char*> g_GPUExtensions = {
	VK_KHR_SWAPCHAIN_EXTENSION_NAME,
};

// validation layers on debug build
#ifdef DEBUG
inline vector<const char*> g_ValidationLayers = {
	"VK_LAYER_KHRONOS_validation",
};
#endif

#endif

inline FT_Library g_FreetypeLibrary;


#endif
