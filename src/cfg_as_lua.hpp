#ifndef INCLUDE_GZ_CFGIO_CFG_AS_LUA_H_
#define INCLUDE_GZ_CFGIO_CFG_AS_LUA_H_

#include <string>
#include <stdint.h>
#include <assert.h>
#include <lua.hpp>
#include <lauxlib.h>
#include <functional>
#include <stack>
#include <common_macro.h>

namespace gz_cfgio{
    namespace detail{
        template <typename T, typename LT, typename = void>
        struct hasFromLua : std::false_type{};

        template <typename DataT, typename LuaT>
        struct hasFromLua<DataT, LuaT, std::void_t<decltype(std::declval<DataT>().FromLua(std::declval<LuaT&>()))>> : std::true_type{};
    }

    enum class LuaValueType : int8_t {
        Nil = LUA_TNIL,
        Boolean	= LUA_TBOOLEAN,
        Lightuserdata = LUA_TLIGHTUSERDATA,
        Number = LUA_TNUMBER,
        String = LUA_TSTRING,
        Table = LUA_TTABLE,	
        Function = LUA_TFUNCTION,
        Userdata = LUA_TUSERDATA,
        Thread = LUA_TTHREAD,
        Globals,
        Unknown = -1,
    };

    class LuaCfgContent;

    #if 0
    class LuaHandler{
    public:

        LuaCfgContent LoadFile(const std::string& filepath);
        void Close();

        static void SetErrorCb(std::function<void (std::string&&)>&& func) { s_error_cb = func; }

        bool GetInteger(lua_Integer& data)
        {
            if(!lua_isinteger(L, -1))
            {
                s_error_cb(std::string("type error! get type : ") + lua_typename(L, lua_type(L, -1)));
                lua_pop(L, 1);
                return false;
            }

            data = lua_tointeger(L, -1);
            lua_pop(L, 1);
            return true;
        }

        bool GetNumber(lua_Number& data)
        {
            if(!lua_isnumber(L, -1))
            {
                s_error_cb(std::string("type error! get type : ") + lua_typename(L, lua_type(L, -1)));
                lua_pop(L, 1);
                return false;
            }

            data = lua_tonumber(L, -1);
            lua_pop(L, 1);
            return true;
        }

        bool GetString(std::string& data)
        {
            if(!lua_isstring(L, -1))
            {
                s_error_cb(std::string("type error! get type : ") + lua_typename(L, lua_type(L, -1)));
                lua_pop(L, 1);
                return false;
            }
            size_t len;
            const char* temp = lua_tolstring(L, -1, &len);
            data.assign(temp, len);
            lua_pop(L, 1);
            return true;
        }

        bool GetGlobal(const char* name, lua_Integer& data)
        {
            GetGlobal2Stack(name);
            return GetInteger(data);
        }

        bool GetGlobal(const char* name, lua_Number& data)
        {
            GetGlobal2Stack(name);
            return GetNumber(data);
        }

        bool GetGlobal(const char* name, std::string& data)
        {
            GetGlobal2Stack(name);
            return GetString(data);
        }

        LuaCfgContent GetGlobalTable(const char* name);

        bool GetTable(const char* name, lua_Integer& data)
        {
            GetTableEntry2Stack(name);
            return GetInteger(data);
        }

        bool GetTable(const char* name, lua_Number& data)
        {
            GetTableEntry2Stack(name);
            return GetNumber(data);
        }

        bool GetTable(const char* name, std::string& data)
        {
            GetTableEntry2Stack(name);
            return GetString(data);
        }

        LuaValueType GetTableEntry2Stack(const char* key_name)
        {
            lua_pushstring(L, key_name);
            return static_cast<LuaValueType>(lua_gettable(L, -2));
        }

        LuaValueType GetGlobal2Stack(const char* name)
        {
            return static_cast<LuaValueType>(lua_getglobal(L, name));
        }

        /*
        bool GetTableEntry2Stack(const std::string& name, int type)
        {
            lua_pushstring(L, name.c_str());
            if(lua_gettable(L, -2) != type)
            {
                s_error_cb("get table entry \"" + name + "\" failed: get " + lua_typename(L, lua_type(L, -1)));
                lua_pop(L, 1);
                return false;
            }
            return true;
        }

        bool GetGlobal2Stack(const std::string& name, int type)
        {
            if(lua_getglobal(L, name.c_str()) != type)
            {
                s_error_cb("get global \"" + name + "\" failed: get " + lua_typename(L, lua_type(L, -1)));
                lua_pop(L, 1);
                return false;
            }
            return true;
        }
        */

    private:
        static std::function<void (std::string&&)> s_error_cb;
    };
    #endif

    class LuaCfgContent{
    public:
        LuaCfgContent(){}

        /*
        template <typename T>
        explicit LuaCfgContent(T& t){
            *this = t.ToLua();
        }
            */

        void get_to(std::string& data)
        {
            GetString(data);
            m_type_stack.pop();
        }

        template <typename T, std::enable_if_t<std::is_floating_point<T>::value, bool> = true>
        void get_to(T& data)
        {
            lua_Number temp_data;
            m_h->GetNumber(temp_data);
            data = temp_data;
            m_type_stack.pop();
        }

        template <typename T, std::enable_if_t<std::is_integral<T>::value, bool> = true>
        void get_to(T& data)
        {
            lua_Integer temp_data;
            m_h->GetInteger(temp_data);
            data = temp_data;
            m_type_stack.pop();
        }

        template <typename T, std::enable_if_t<detail::hasFromLua<T, LuaCfgContent>::value, bool> = true>
        void get_to(T& data)
        {
            data.FromLua(*this);
            m_type_stack.pop();
        }

        template <typename T>
        operator T()
        {
            T data;
            get_to(data);
            return std::move(data);
        }

        LuaCfgContent& operator[](const char* name)
        {
            switch(m_type_stack.top())
            {
            case LuaValueType::Globals:
                m_type_stack.push(GetGlobal2Stack(name));
                break;
            case LuaValueType::Table:
                m_type_stack.push(GetTableEntry2Stack(name));
                break;
            default:
                //throw error
            }
            return *this;
        }

    //lua operate
    protected:
        static LuaCfgContent LoadFile(const std::string& filepath);

        void Close();

        static void SetErrorCb(std::function<void (std::string&&)>&& func) { s_error_cb = func; }

        bool GetInteger(lua_Integer& data)
        {
            if(!lua_isinteger(L, -1))
            {
                s_error_cb(std::string("type error! get type : ") + lua_typename(L, lua_type(L, -1)));
                lua_pop(L, 1);
                return false;
            }

            data = lua_tointeger(L, -1);
            lua_pop(L, 1);
            return true;
        }

        bool GetNumber(lua_Number& data)
        {
            if(!lua_isnumber(L, -1))
            {
                s_error_cb(std::string("type error! get type : ") + lua_typename(L, lua_type(L, -1)));
                lua_pop(L, 1);
                return false;
            }

            data = lua_tonumber(L, -1);
            lua_pop(L, 1);
            return true;
        }

        bool GetString(std::string& data)
        {
            if(!lua_isstring(L, -1))
            {
                s_error_cb(std::string("type error! get type : ") + lua_typename(L, lua_type(L, -1)));
                lua_pop(L, 1);
                return false;
            }
            size_t len;
            const char* temp = lua_tolstring(L, -1, &len);
            data.assign(temp, len);
            lua_pop(L, 1);
            return true;
        }

        bool GetGlobal(const char* name, lua_Integer& data)
        {
            GetGlobal2Stack(name);
            return GetInteger(data);
        }

        bool GetGlobal(const char* name, lua_Number& data)
        {
            GetGlobal2Stack(name);
            return GetNumber(data);
        }

        bool GetGlobal(const char* name, std::string& data)
        {
            GetGlobal2Stack(name);
            return GetString(data);
        }

        LuaCfgContent GetGlobalTable(const char* name);

        bool GetTable(const char* name, lua_Integer& data)
        {
            GetTableEntry2Stack(name);
            return GetInteger(data);
        }

        bool GetTable(const char* name, lua_Number& data)
        {
            GetTableEntry2Stack(name);
            return GetNumber(data);
        }

        bool GetTable(const char* name, std::string& data)
        {
            GetTableEntry2Stack(name);
            return GetString(data);
        }

        LuaValueType GetTableEntry2Stack(const char* key_name)
        {
            lua_pushstring(L, key_name);
            return static_cast<LuaValueType>(lua_gettable(L, -2));
        }

        LuaValueType GetGlobal2Stack(const char* name)
        {
            return static_cast<LuaValueType>(lua_getglobal(L, name));
        }

        /*
        bool GetTableEntry2Stack(const std::string& name, int type)
        {
            lua_pushstring(L, name.c_str());
            if(lua_gettable(L, -2) != type)
            {
                s_error_cb("get table entry \"" + name + "\" failed: get " + lua_typename(L, lua_type(L, -1)));
                lua_pop(L, 1);
                return false;
            }
            return true;
        }

        bool GetGlobal2Stack(const std::string& name, int type)
        {
            if(lua_getglobal(L, name.c_str()) != type)
            {
                s_error_cb("get global \"" + name + "\" failed: get " + lua_typename(L, lua_type(L, -1)));
                lua_pop(L, 1);
                return false;
            }
            return true;
        }
        */

    private:
        static std::function<void (std::string&&)> s_error_cb;
    private:
        friend class LuaHandler;
        LuaCfgContent(lua_State* l, LuaValueType t) : L(l){
            m_type_stack.push(t);
        }

    private:
        lua_State *L = nullptr;
        std::stack<LuaValueType> m_type_stack;
    };
}

namespace gz_cfgio{//namespace begin

std::function<void (std::string&&)> LuaHandler::s_error_cb = [](std::string&& err){
                std::cout << "error : " << err << std::endl;
            };

inline LuaCfgContent LuaHandler::LoadFile(const std::string& filepath)
{
    L = luaL_newstate();

    if (luaL_loadfilex(L, filepath.c_str(), nullptr) != LUA_OK || lua_pcall(L, 0, 0, 0) != LUA_OK)
    {
        s_error_cb("Load file \"" + filepath + "\" failed, " + lua_tostring(L, -1));
        lua_pop(L, 1);
        return LuaCfgContent();
    }

    return LuaCfgContent(this, LuaValueType::Globals);
}

LuaCfgContent LuaHandler::GetGlobalTable(const char* name)
{
    if(GetGlobal2Stack(name) != LuaValueType::Table)
    {
        s_error_cb(std::string("type error! get type : ") + lua_typename(L, lua_type(L, -1)));
        lua_pop(L, 1);
        return LuaCfgContent();
    }
    return LuaCfgContent(this, LuaValueType::Table);
}

inline void LuaHandler::Close()
{
    if(L)
        lua_close(L);
}

}//namespace gz_cfgio end

#endif //INCLUDE_GZ_CFGIO_CFG_AS_LUA_H_
