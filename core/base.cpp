#include "base.h"


// ----------------------------------------------------------------------------------------------------
// Utility

/**
 *	check if a file can be found at given location
 *	\param path: path to check
 *	\returns true if file could be accessed
 *	\note for use in debug cases only, in release checking for data that is guaranteed is not good practice
 */
bool check_file_exists(const char* path)
{
	struct stat tf;
	return stat(path,&tf)==0;
}

/**
 *	read a binary file & return contents
 *	\param path: path to binary file
 *	\param buffer_size: variable to write size of the binary file contents to
 *	\returns pointer to extracted byte memory on heap
 *	\note returned memory has to be freed after using
 */
u8* read_file_binary(const char* path,u32& buffer_size)
{
	FILE* __File = fopen(path,"rb");
	COMM_ERR_COND(!__File,"could not open file in order to read it's binary information");
	fseek(__File,0,SEEK_END);
	buffer_size = ftell(__File);
	rewind(__File);
	u8* __Buffer = (u8*)malloc(buffer_size);
	fread(__Buffer,1,buffer_size,__File);
	fclose(__File);
	return __Buffer;
}

/**
 *	split line into words
 *	\param words: output vector for words
 *	\param line: raw input line
 */
void split_words(vector<string>& words,string& line)
{
	std::stringstream __Stream(line);
	string __Word;
	while (__Stream>>__Word) words.push_back(__Word);
}


// ----------------------------------------------------------------------------------------------------
// Low-Level Data

/**
 *	memory allocation for requested amount of bits with subsequent neutralization
 *	\param size: size of bit sequence. this is the exact amount of needed bits, not in fact a bytelength
 */
BitwiseWords::BitwiseWords(size_t size)
{
	m_Size = (size+MEM_WIDTH-1)>>MEM_SHIFT;
	m_Data = (__system_word*)malloc(m_Size*sizeof(__system_word));
	reset();
}

/**
 *	copy constructor implementation
 *	\param o: source bitwise data to be copied
 */
BitwiseWords::BitwiseWords(const BitwiseWords& o)
{
	m_Size = o.m_Size;
	m_Data = (__system_word*)malloc(m_Size*sizeof(__system_word));
	memcpy(m_Data,o.m_Data,m_Size*sizeof(__system_word));
}


// ----------------------------------------------------------------------------------------------------
// Memory Resource Chunk

/**
 *	initialize chunk resource
 *	\param size: size of entire unsegmented resource chunk in bytes
 */
void MemoryChunkResource::allocate(size_t size)
{
	m_FullSize = size;
	m_MemorySegments.push_back({
			.offset = 0,
			.range = size
		});
}

/**
 *	request segment of uniform buffer memory, works as gpu malloc for chaotic memory like vbos
 *	\param size: required memory size
 *	\returns offset to beginning of acquired memory segment
 */
size_t MemoryChunkResource::acquire_memory_segment(size_t size)
{
	size_t __Delta = m_FullSize;

	// search for most fitting segment
	size_t i,__Segment = m_MemorySegments.size();
	for (i=0;i<m_MemorySegments.size();i++)
	{
		if (m_MemorySegments[i].range<size||(m_MemorySegments[i].range-size)>=__Delta) continue;
		__Segment = i;
		__Delta = m_MemorySegments[i].range-size;
	}
	COMM_ERR_COND(__Segment==m_MemorySegments.size(),
				  "MRC: memory is fully allocated or segmented. size: %lu",size);

	// split segment
	MemoryRange __SelectedSegment = m_MemorySegments[__Segment];
	if (size<__SelectedSegment.range)
	{
		m_MemorySegments.push_back({
				.offset = __SelectedSegment.offset+size,
				.range = __SelectedSegment.range-size
			});
	}
	m_MemorySegments[__Segment] = m_MemorySegments.back();
	m_MemorySegments.pop_back();

	return __SelectedSegment.offset;
}

/**
 *	request segment of uniform buffer memory, works as gpu malloc for aligned memory like ubos
 *	\param size: required memory size
 *	\returns offset to beginning of acquired memory segment
 */
size_t MemoryChunkResource::acquire_memory_segment_aligned(size_t size)
{
	size_t __SizeAligned = (size+63)&~(size_t)63;
	return acquire_memory_segment(__SizeAligned);
}

/**
 *	free memory segment
 *	\param seg: segment guaranteed to be free
 */
void MemoryChunkResource::free_memory_segment(MemoryRange seg)
{
	for (size_t i=0;i<m_MemorySegments.size();i++)
	{
		MemoryRange& p_MemorySegment = m_MemorySegments[i];

		// check if freed segment directly preceeds or succeeds current segment & combine
		if (seg.end()==p_MemorySegment.offset) p_MemorySegment.offset = seg.offset;
		else if (seg.offset==p_MemorySegment.end()) p_MemorySegment.range += seg.range;
	}

	// merge iteration
	bool __Merge = false;
	for (size_t i=0;i<m_MemorySegments.size()-1;i++)
	{
		for (size_t j=i+1;j<m_MemorySegments.size();)
		{
			if (m_MemorySegments[i].end()>=m_MemorySegments[j].offset
				||m_MemorySegments[i].offset<=m_MemorySegments[j].end())
			{
				// merge segments
				size_t __FurthestEnd = std::max(m_MemorySegments[i].end(),m_MemorySegments[j].end());
				m_MemorySegments[i].offset = std::min(m_MemorySegments[i].offset,m_MemorySegments[j].offset);
				m_MemorySegments[i].range = __FurthestEnd-m_MemorySegments[i].offset;

				// effectively remove comparing segments by overwriting with last segment info
				m_MemorySegments[j] = m_MemorySegments[m_MemorySegments.size()-1];

				// found merging segments, continue
				__Merge = true;
				break;
			}
			else j++;
		}
	}

	// remove segment after merge
	if (__Merge) m_MemorySegments.pop_back();
}


// ----------------------------------------------------------------------------------------------------
// Signals Between Threads

/**
 *	start to wait for a continue signal
 */
void ThreadSignal::wait()
{
	std::unique_lock<std::mutex> lock(mutex);
	cv.wait(lock,[this]{ return !semaphore; });
}

/**
 *	signal all threads listening to continue with procedure
 *	\param force: (default=false) force proceeding regardless of semaphore state
 */
void ThreadSignal::proceed(bool force)
{
	{
		std::lock_guard<std::mutex> lock(mutex);
		semaphore--;
		semaphore *= !force;
	}
	cv.notify_one();
}

/**
 *	signal subprocess to vanish
 */
void ThreadSignal::exit()
{
	running = false;
	proceed(true);
}


// ----------------------------------------------------------------------------------------------------
// Rectangle Logic

/**
 *	determines if the given point is intersecting with the rect
 *	\param point: point in 2D space to check relationship with rect
 *	\returns true if point is inside rect bounds
 */
bool Rect::intersects(vec2 point)
{
	return (point.x<extent.x&&point.x>position.x)&&(point.y<extent.y&&point.y>position.y);
}

/**
 *	intersection test of this rect with the passed rect
 *	\param r: potentially intersecting rect
 *	\returns true of the two rects intersect
 */
bool Rect::intersects(const Rect& r)
{
	return !(position.x>=(r.position.x+r.extent.x)||(position.x+extent.x)<=r.position.x
			 ||position.y>=(r.position.y+r.extent.y)||(position.y+extent.y)<=r.position.y);
}

/**
 *	determines if the given rect is contained in this rect
 *	\param r: potentially contained rect
 *	\returns true if the passed rect is contained in this rect
 */
bool Rect::contains(const Rect& r)
{
	return r.position.x>=position.x&&r.position.y>=position.y
			&&(r.position.x+r.extent.x)<=(position.x+extent.x)&&(r.position.y+r.extent.y)<=(position.y+extent.y);
}


// ----------------------------------------------------------------------------------------------------
// 3D Transform

/**
 *	transform object
 *	\param p: object position
 *	\param s: object scale
 *	\param r: object rotation
 */
void Transform3D::transform(vec3 p,f32 s,vec3 r)
{
	translate(p);
	scale(s);
	rotate(r);
}

/**
 *	transform object
 *	\param p: object position
 *	\param s: object scale
 *	\param r: object rotation
 */
void Transform3D::transform(vec3 p,vec3 s,vec3 r)
{
	translate(p);
	scale(s);
	rotate(r);
}

/**
 *	transform object around arbitrary origin
 *	\param p: object position
 *	\param s: object scale
 *	\param r: object rotation
 *	\param a: arbitrary point of origin
 */
void Transform3D::transform(vec3 p,f32 s,vec3 r,vec3 a)
{
	model = mat4(1.f);
	translate(a-position());
	transform(position()+p-a,s,r);
}

/**
 *	transform object around arbitrary origin
 *	\param p: object position
 *	\param s: object scale
 *	\param r: object rotation
 *	\param a: arbitrary point of origin
 */
void Transform3D::transform(vec3 p,vec3 s,vec3 r,vec3 a)
{
	model = mat4(1.f);
	translate(a-position());
	transform(position()+p-a,s,r);
}

/**
 *	translate object position
 *	\param p: object position
 */
void Transform3D::translate(vec3 p)
{
	model = glm::translate(model,p);
}

/**
 *	set model scaling
 *	\param s: scaling, 1.f is default size
 */
void Transform3D::scale(f32 s)
{
	model[0][0] = s;
	model[1][1] = s;
	model[2][2] = s;
}

/**
 *	set model scaling by axis
 *	\param s: scaling by axis
 */
void Transform3D::scale(vec3 s)
{
	model[0][0] = s.x;
	model[1][1] = s.y;
	model[2][2] = s.z;
}

/**
 *	scale object around arbitrary origin
 *	\param s: scaling, 1.f is default size
 *	\param a: arbitrary point of origin
 *	\param r: rotation after scale
 */
void Transform3D::scale(f32 s,vec3 a,vec3 r)
{
	model = glm::mat4(1.f);
	translate(a-position());
	transform(position()-a,s,r);
}

/**
 *	scale object by axis around arbitrary origin
 *	\param s: scaling, 1.f is default size
 *	\param a: arbitrary point of origin
 *	\param r: rotation after scale
 */
void Transform3D::scale(vec3 s,vec3 a,vec3 r)
{
	model = glm::mat4(1.f);
	translate(a-position());
	transform(position()-a,s,r);
}

/**
 *	rotate model around the x axis
 *	\param x: rotation around x in degrees
 */
void Transform3D::rotate_x(f32 x)
{
	model = glm::rotate(model,glm::radians(x),vec3(1,0,0));
}

/**
 *	rotate model around the y axis
 *	\param y: rotation around y in degrees
 */
void Transform3D::rotate_y(f32 y)
{
	model = glm::rotate(model,glm::radians(y),vec3(0,1,0));
}

/**
 *	rotate model around the z axis
 *	\param z: rotation around z in degrees
 */
void Transform3D::rotate_z(f32 z)
{
	model = glm::rotate(model,glm::radians(z),vec3(0,0,1));
}

/**
 *	set model rotation
 *	\param r: object rotation
 */
void Transform3D::rotate(vec3 r)
{
	rotate_x(r.x);
	rotate_y(r.y);
	rotate_z(r.z);
}

/**
 *	rotate model around an arbitrary origin
 *	\param r: object rotation
 *	\param a: arbitrary point of origin
 */
void Transform3D::rotate(vec3 r,vec3 a)
{
	f32 __ScaleFactor = model[0][0];  // FIXME !!this is only true for simple transformation
	model = mat4(1.f);
	translate(a-position());
	rotate(r);
	transform(position()-a,__ScaleFactor,r);
}
// FIXME yes, this is actually broken unfortunately. what a surprise, scaling is the culprit

/**
 *	reset model transform values and model matrix
 */
void Transform3D::reset()
{
	model = mat4(1.f);
}

/**
 *	extract position component from model matrix
 *	\returns position vector
 */
inline vec3 Transform3D::position()
{
	return model[3];
}


// ----------------------------------------------------------------------------------------------------
// Coordinate System
//
// In both versions the 2D coordinate system is in 16:9 ratio & clipped by the ranges (x: 1920, y: 720).
// Axis orientations are following the concept of a mathematical coordinate system (+x right, +y up)!
// 2D components can additionally sort by depth, which is clipped inside the range (near: ~0, far: 10).
// Another left-handed coordinate system here to make +z to go along with the view direction.
// Higher means farther!
//

/**
 *	coordinate system setup for 2D objects. flipped top to bottom definition in vulkan as opposed to ogl
 *	\param xaxis: maximum range for visible geometry on x-axis
 *	\param yaxis: maximum range for visible geometry on y-axis
 */
CoordinateSystem2D::CoordinateSystem2D(f32 xaxis,f32 yaxis)
{
	view = glm::lookAt(vec3(0,-.0001f,1),vec3(.0f),vec3(0,0,1));
#ifdef VKBUILD
	proj = glm::orthoLH(.0f,xaxis,yaxis,.0f,.1f,10.f);
#else
	proj = glm::ortho(.0f,xaxis,.0f,yaxis,.1f,10.f);
#endif
}


// ----------------------------------------------------------------------------------------------------
// Camera
//
// The camera adheres to a left-handed, z-up coordinate system (+x right side, +y view direction, +z up).
//

/**
 *	create 3D camera
 *	\param tgt: starting camera view focus target
 *	\param dist: distance from target to camera
 *	\param p: camera rotation pitch
 *	\param y: camera rotation yaw
 *	\param w: screen resolution width, can also be downscaled to ratio
 *	\param h: screen resolution height, can also be downscaled to ratio
 *	\param ifov: field of view in degrees
 *	\param f: (default 10000.f) far plane view distance
 */
Camera3D::Camera3D(vec3 tgt,f32 dist,f32 p,f32 y,f32 w,f32 h,f32 ifov,f32 f)
	: target(tgt),distance(dist),pitch(p),yaw(y),fov(ifov),far(f),m_Ratio(w/h)
{
	update();
	project();
}

/**
 *	create orthographic 3D camera
 *	\param tgt: starting camera view focus target
 *	\param dist: distance from target to camera
 *	\param p: camera rotation pitch
 *	\param y: camera rotation yaw
 *	\param w: screen resolution width, can also be downscaled to ratio
 *	\param h: screen resolution height, can also be downscaled to ratio
 *	\param f: (default 10000.f) far plane view distance
 */
Camera3D::Camera3D(vec3 tgt,f32 dist,f32 p,f32 y,u32 w,u32 h,f32 f)
	: target(tgt),distance(dist),pitch(p),yaw(y),width(w),height(h),far(f)
{
	update();
	orthographics();
}

/**
 *	create orthographic 3D camera
 *	\param tgt: starting camera view focus target
 *	\param p: camera position
 *	\param w: screen resolution width, can also be downscaled to ratio
 *	\param h: screen resolution height, can also be downscaled to ratio
 *	\param f: (default 10000.f) far plane view distance
 */
Camera3D::Camera3D(vec3 tgt,vec3 p,u32 w,u32 h,f32 f)
	: target(tgt),position(p),width(w),height(h),far(f)
{
	force_position();
	orthographics();
}

/**
 *	update camera view matrix based on position and target parameters
 */
void Camera3D::update()
{
	position = vec3(-cos(pitch)*sin(yaw),-cos(pitch)*cos(yaw),sin(pitch))*distance+target;
	view = glm::lookAt(position,target,up);
}

/**
 *	update camera view matrix with forced position vector
 */
void Camera3D::force_position()
{
	view = glm::lookAt(position,target,up);
}

/**
 *	update camera projection
 */
void Camera3D::project()
{
	proj = glm::perspective(glm::radians(fov),m_Ratio,near,far);
#ifdef VKBUILD
	proj[1][1] *= -1;
#endif
}

/**
 *	calculate camera projection orthographically
 */
void Camera3D::orthographics()
{
	f32 hwidth = width>>1;
	f32 hheight = height>>1;
	proj = glm::ortho(-hwidth,hwidth,-hheight,hheight,near,far);
#ifdef VKBUILD
	proj[1][1] *= -1;
#endif
}

/**
 *	set camera roll
 *	\param r: camera roll in degrees
 */
void Camera3D::roll(f32 r)
{
	up = glm::rotate(glm::mat4(1.f),glm::radians(r),target-position)*vec4(COORDINATE_SYSTEM_ORIENTATION,.0f);
}


// ----------------------------------------------------------------------------------------------------
// Surround Cubed Camera

// distict camera view matrix calculation attributes for cubed view
struct CameraCubeViewTuple
{
	vec3 direction;
	vec3 up;
};

// constant to form a full cube through full view matrix ensemble for each side
// this supports capture !!!!for +y up +z forward!!!! conforming to import cubemap imagery in
// skybox vertex shader. that means the artificial scene capture also has to be in this awful coordinate system
static const CameraCubeViewTuple __cubecam_view_attribs[6] = {
	{ vec3( 1, 0, 0),vec3( 0, 0, 1) },	// +X
	{ vec3(-1, 0, 0),vec3( 0, 0, 1) },	// -X
	{ vec3( 0, 0,-1),vec3( 0, 1, 0) },	// -Y  this capture is actually +y, but enum position is flipped in load
	{ vec3( 0, 0, 1),vec3( 0,-1, 0) },	// +Y
	{ vec3( 0, 1, 0),vec3( 0, 0, 1) },	// +Z
	{ vec3( 0,-1, 0),vec3( 0, 0, 1) },	// -Z
};

/**
 *	TODO
 */
CameraCube::CameraCube(vec3 pos,f32 f)
	: position(pos),far(f)
{
	update();
	project();
}

/**
 *	TODO
 */
void CameraCube::update()
{
	for (u8 i=0;i<6;i++)
	{
		view[i] = glm::lookAt(position,position+__cubecam_view_attribs[i].direction,
							  __cubecam_view_attribs[i].up);
	}
}

/**
 *	TODO
 */
void CameraCube::project()
{
	proj = glm::perspective(glm::radians(90.f),1.f,.1f,far);
#ifdef VKBUILD
	proj[1][1] *= -1;
#endif
}


// ----------------------------------------------------------------------------------------------------
// Physics Utility Section

/**
 *	create intertia effected target position that updates a linear applied vectorial position
 *	\param t: amount of time in seconds the momentum takes to snap to target position
 *	\note !WARNING! this is not intended for usage with character movement! the user would loose precision.
 *			of course many modern vgs don't care about this as a tradeoff for "realistic" physical movement
 */
TargetMomentumSnap::TargetMomentumSnap(f32 t)
	: m_Omega(2.f/t) {  }

/**
 *	update momentum based position to snap to given target position
 *	\param pos: reference to current position, that should be transformed towards target
 *	\param dt: delta time to apply to integration steps
 */
void TargetMomentumSnap::update(vec3& pos,f32 dt)
{
	f32 __e = fast_exp3(m_Omega*dt);
	vec3 __Delta = pos-target;
	vec3 __v = (momentum+m_Omega*__Delta)*dt;
	momentum = (momentum-m_Omega*__v)*__e;
	pos = target+(__Delta+__v)*__e;
}
