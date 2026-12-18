#pragma once

// Public and interface-level types for uRender matching 2014 SDKRedux x64 ABI.

struct _obb;
struct editable;
struct coloranim;
class gather_context;
class renderable;
class env_effect_base;
class rshader;
class rtexture;
class model_base;
class model_mesh;
class light_proxy;

namespace vformat
{
	struct v_XYZ;
}

namespace uspatial
{
	class collider;
}

namespace flares
{
	class instance;
	class manager;
}

namespace textures
{
	class handle_def;
	struct alias;
	struct cslot;
}

namespace choose
{
	struct item;
}

template <typename T, int BucketCount>
class hash_asset_container;

namespace pformat
{
	enum type : int
	{
		_DXT1       = 0,
		_DXT5       = 1,
		_4xU8n      = 2,
		_4xS8n      = 3,
		_2xU8n      = 4,
		_D24S8      = 6,
		_D32F       = 7,
		_1xFP32     = 8,
		_4xFP16     = 9,
		_4xU16      = 10,
		_1xU8n      = 11,
		_DXT1T      = 12,
		_4xU8n_sRGB = 13,
		_1xFP32DYN  = 16,
		_PPS        = 17,
		_2xU8nL     = 18,
		_4xU8nL     = 19,
		_1xU8nx16   = 21,
		_1xFP32x16  = 22,
	};
}

namespace urender
{
	enum primitive_type : int
	{
		pt_unknown   = 0,
		pt_pointlist = 1,
		pt_linelist  = 2,
		pt_linestrip = 3,
		pt_trilist   = 4,
		pt_quadlist  = 13,
	};

	enum h_alignment : int
	{
		alh_left   = 0,
		alh_right  = 1,
		alh_center = 2,
	};

	enum v_alignment : int
	{
		alv_top    = 0,
		alv_bottom = 1,
		alv_center = 2,
	};

	struct resource_incdec
	{
		template <typename T>
		static inline int inc(T* obj)
		{
			obj->AddRef();
			return 1;
		}

		template <typename T>
		static inline int dec(T* obj)
		{
			return obj->Release() == 0;
		}
	};

	template <typename PtrType, typename IncDec>
	class font_functionality
	{
	};

	template <typename PtrType, typename IncDec>
	class shader_functionality
	{
	};

	template <typename PtrType, typename IncDec>
	class texture_functionality
	{
	};
}

namespace gtl
{
	// COM smart pointer matching 2014 ABI (sizeof == 8).
	template <
		typename object_type,
		typename base_type = void,
		template <typename, typename> class functionality = intrusive_default_functionality,
		typename inc_dec = urender::resource_incdec>
	class intrusive_ptr_com : public functionality<intrusive_ptr_com<object_type, base_type, functionality, inc_dec>, inc_dec>
	{
	private:
		typedef intrusive_ptr_com<object_type, base_type, functionality, inc_dec> self_type;
		object_type* _object = nullptr;

		inline void dec()
		{
			if (_object)
			{
				inc_dec::dec(_object);
				_object = nullptr;
			}
		}

	public:
		intrusive_ptr_com() = default;
		intrusive_ptr_com(object_type* rhs) { set(rhs); }
		intrusive_ptr_com(const self_type& rhs) { set(rhs._object); }
		template <typename other_type>
		intrusive_ptr_com(const intrusive_ptr_com<other_type, base_type, functionality, inc_dec>& rhs)
		{
			set(static_cast<object_type*>(rhs.get()));
		}
		~intrusive_ptr_com() { dec(); }

		self_type& operator=(object_type* rhs) { set(rhs); return *this; }
		self_type& operator=(const self_type& rhs) { set(rhs._object); return *this; }
		template <typename other_type>
		self_type& operator=(const intrusive_ptr_com<other_type, base_type, functionality, inc_dec>& rhs)
		{
			set(static_cast<object_type*>(rhs.get()));
			return *this;
		}

		void set(object_type* rhs)
		{
			if (_object == rhs)
				return;
			if (rhs)
				inc_dec::inc(rhs);
			dec();
			_object = rhs;
		}

		void attach(object_type* raw)
		{
			dec();
			_object = raw;
		}

		object_type** put()
		{
			dec();
			return &_object;
		}

		void reset() { dec(); }

		object_type* get() const { return _object; }
		object_type* operator->() const { return _object; }
		operator object_type*() const { return _object; }
		explicit operator bool() const { return _object != nullptr; }
		bool operator!() const { return _object == nullptr; }
	};
}

namespace urender
{
	class font : public gtl::intrusive_base
	{
	public:
		virtual ~font() = default;
	};
	static_assert(sizeof(font) == 24, "urender::font must be 24 bytes");

	class texture : public gtl::intrusive_base
	{
	public:
		virtual ~texture() = default;
	};
	static_assert(sizeof(texture) == 24, "urender::texture must be 24 bytes");

	class shader : public gtl::intrusive_base
	{
	public:
		virtual ~shader() = default;
	};
	static_assert(sizeof(shader) == 24, "urender::shader must be 24 bytes");

	class isnapshot : public gtl::intrusive_base
	{
	public:
		virtual void space(u32 bytes) = 0;
		virtual ~isnapshot() = default;
		virtual void width(u32 w) = 0;
		virtual void height(u32 h) = 0;
		virtual void step(u32 s) = 0;
		virtual void w(u8* data, u32 bytes) = 0;
		virtual void w_pixel8(u8 r, u8 g, u8 b, u8 a) = 0;
		virtual void w_pixel16(u16 r, u16 g, u16 b, u16 a) = 0;
	};
	static_assert(sizeof(isnapshot) == 24, "urender::isnapshot must be 24 bytes");

	struct vtable_at_top
	{
		virtual ~vtable_at_top() = default;
	};
	static_assert(sizeof(vtable_at_top) == 8, "vtable_at_top must be 8 bytes");

	static_assert(sizeof(intrusive_base_model) == 16, "urender::intrusive_base_model must be 16 bytes");

	struct visy
	{
		_sphere sphere{};
		_aabb3 box{};
		u32 frame2test = 0;
		u32 frame_visible = 0;
		u32 frame_hidden = 0;
		float lod = 0.0f;
	};
	static_assert(sizeof(visy) == 64, "urender::visy must be 64 bytes");

	class model : public vtable_at_top, public intrusive_base_model
	{
	public:
		visy vis{};
		u32 order = 0;
	};
	static_assert(sizeof(model) == 112, "urender::model must be 112 bytes");

	struct light_flags // orig: urender::light_data::<unnamed_type_flags>
	{
		u32 type         : 4;
		u32 tric         : 1;
		u32 volumetric   : 1;
		u32 active       : 1;
		u32 playershadow : 1;
		u32 scurve       : 8;
		u32 pure         : 1;
		u32 envlink      : 1;
		u32 faces        : 6;
		u32 modified     : 1;
		u32 shaderdirty  : 1;
		u32 sscale       : 1;
		u32 skip_stealth : 1;
		u32 omni_stealth : 1;
		u32 mul_by_ao    : 1;
		u32 unused_padding : 2;
	};
	static_assert(sizeof(light_flags) == 4, "light_flags must be 4 bytes");

	struct light_data
	{
		light_flags flags{};
		_vec3<float> position{};
		_vec3<float> direction{};
		_vec3<float> right{};
		float range_near = 0.0f;
		float range_far = 0.0f;
		float cone = 0.0f;
		float quality = 0.0f;
		str_shared texture{};
		const coloranim* color_ca = nullptr;
		u32 color_ca_begin = 0;
		_vec3<float> color_middle{};
		_vector color{};
		_vec3<float> color_back{};
		_vec3<float> ellipse_scale{};
		_vec2<float> quad_sizes{};
		gtl::weak_ptr<uobject> dbg_object{};
		volatile int dbg_access_cnt = 0;
	};
	static_assert(sizeof(light_data) == 160, "urender::light_data must be 160 bytes");

	class light : public vtable_at_top, public gtl::intrusive_base, public light_data
	{
	};
	static_assert(sizeof(light) == 192, "urender::light must be 192 bytes");

	struct res_mode
	{
		u32 x = 0;
		u32 y = 0;
	};
	static_assert(sizeof(res_mode) == 8, "urender::res_mode must be 8 bytes");

	struct enum_roption
	{
		struct r_option_item
		{
			const char* _item_name = nullptr;
			const char* _item_value = nullptr;
		};
		static_assert(sizeof(r_option_item) == 16, "r_option_item must be 16 bytes");

		u_vector<r_option_item, allocator_t, u16> _available_values;
		uconsole::cmd_integer* _console_roption = nullptr;
	};
	static_assert(sizeof(enum_roption) == 40, "urender::enum_roption must be 40 bytes");

	struct portal_def
	{
		u_svector<_vector, 8, u16> _poly;
		u16 _back = 0;
		u16 _front = 0;
		str_shared _name;
		u32 _non_walkable = 0;
	};
	static_assert(sizeof(portal_def) == 192, "urender::portal_def must be 192 bytes");

	struct water_config
	{
		gtl::intrusive_ptr<rtexture, gtl::intrusive_base, texture_functionality, gtl::thread_safe_inc_dec<gtl::intrusive_base>> tex;
		gtl::intrusive_ptr<rtexture, gtl::intrusive_base, texture_functionality, gtl::thread_safe_inc_dec<gtl::intrusive_base>> mask;
		_vec4<float> color{};
		_vec3<float> opacity{};
		float fresnel = 0.0f;
		float density = 0.0f;
		_vec3<float> tile{};
		float speed = 0.0f;
		float bump_intensity = 0.0f;
		float distort_intensity = 0.0f;
		float distort_distant_fade = 0.0f;
		float farplane = 0.0f;
		float refl_dist_limit = 0.0f;
		float transp_depth = 0.0f;
		float angle = 0.0f;
		bool reflectgeom = false;
		bool reflectplayer = false;
		bool sunshadow = false;
		bool envlit = false;
		u16 memreserve = 0;
	};
	static_assert(sizeof(water_config) == 104, "urender::water_config must be 104 bytes");

	struct du_streamer_base
	{
		void* _pv_base = nullptr;
		void* _pv = nullptr;
		u32 vtype = 0;
		u32 base = 0;
		u32 size = 0;
		gtl::intrusive_ptr<rshader, gtl::intrusive_base, shader_functionality, gtl::thread_safe_inc_dec<gtl::intrusive_base>> shader;
		str_shared technique;
		primitive_type pt = pt_unknown;
	};
	static_assert(sizeof(du_streamer_base) == 56, "urender::du_streamer_base must be 56 bytes");

	class du_graph
	{
	public:
		virtual ~du_graph() = default;
	};
	static_assert(sizeof(du_graph) == 8, "urender::du_graph must be 8 bytes");

	class du_text_box
	{
	public:
		virtual ~du_text_box() = default;
	};

	typedef gtl::intrusive_ptr_com<IUnknown, void, gtl::intrusive_default_functionality, resource_incdec> com_unknown_ptr;
	typedef gtl::intrusive_ptr<rshader, gtl::intrusive_base, shader_functionality, gtl::thread_safe_inc_dec<gtl::intrusive_base>> shader_ptr;
	typedef gtl::intrusive_ptr<rtexture, gtl::intrusive_base, texture_functionality, gtl::thread_safe_inc_dec<gtl::intrusive_base>> texture_ptr;
	typedef gtl::intrusive_ptr<font, gtl::intrusive_base, font_functionality, gtl::thread_safe_inc_dec<gtl::intrusive_base>> font_ptr;
	typedef gtl::intrusive_ptr<model_base, intrusive_base_model, gtl::intrusive_default_functionality, gtl::thread_safe_inc_dec<intrusive_base_model>> model_ptr;
	typedef gtl::intrusive_ptr<light_proxy, gtl::intrusive_base, gtl::intrusive_default_functionality, gtl::thread_safe_inc_dec<gtl::intrusive_base>> light_ptr;
	typedef gtl::intrusive_ptr<isnapshot, gtl::intrusive_base, gtl::intrusive_default_functionality, gtl::thread_safe_inc_dec<gtl::intrusive_base>> snapshot_ptr;
	typedef gtl::intrusive_ptr<textures::handle_def, intrusive_base_pool, gtl::intrusive_default_functionality, gtl::thread_safe_inc_dec<intrusive_base_pool>> texture_handle_ptr;
}
