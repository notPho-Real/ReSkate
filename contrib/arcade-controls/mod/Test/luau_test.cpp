// Test-only sandbox for actual plugin modules, using the SDK's vendored Luau.
#include "lua.h"
#include "lualib.h"
#include "luacode.h"
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
int main(int argc,char** argv) {
    if(argc!=2)return 2;
    std::ifstream input(argv[1]);if(!input)return 2;
    const std::string source((std::istreambuf_iterator<char>(input)),{});
    std::size_t size{};
    char* code=luau_compile(source.data(),source.size(),nullptr,&size);
    if(!code)return 2;
    lua_State* root=luaL_newstate();
    if(!root){std::free(code);return 2;}
    luaL_openlibs(root);luaL_sandbox(root);
    lua_State* state=lua_newthread(root);luaL_sandboxthread(state);
    int result=luau_load(state,"control-plugin-tests",code,size,0);
    std::free(code);
    if(!result)result=lua_pcall(state,0,0,0);
    if(result)std::cerr<<(lua_tostring(state,-1)?lua_tostring(state,-1):"unknown Luau failure")<<'\n';
    lua_close(root);return result?1:0;
}
