/*!
 * \file   test_plugin_loading.cpp
 * \brief  Minimal test to verify MTI Perfetto plugin loads correctly
 * \date   February 2026
 */

#include <dlfcn.h>
#include <cstdio>
#include <cstdlib>

// Forward declarations from MTI SDK
namespace eslapi {
    class CAInterface;
    typedef const char* if_name_t;
    typedef unsigned int if_rev_t;
}

// Entry point function signature
typedef eslapi::CAInterface* (*GetCAInterfaceFunc)();

int main(int argc, char* argv[]) {
    const char* plugin_path = "./perfetto_trace.so";
    
    if (argc > 1) {
        plugin_path = argv[1];
    }
    
    fprintf(stderr, "[TEST] Attempting to load plugin: %s\n", plugin_path);
    
    // Load the plugin
    void* handle = dlopen(plugin_path, RTLD_LAZY);
    if (!handle) {
        fprintf(stderr, "[ERROR] Failed to load plugin: %s\n", dlerror());
        return EXIT_FAILURE;
    }
    fprintf(stderr, "[TEST] ✓ Plugin loaded successfully\n");
    
    // Look up the GetCAInterface function
    dlerror();  // clear any previous errors
    GetCAInterfaceFunc GetCAInterface = (GetCAInterfaceFunc)dlsym(handle, "GetCAInterface");
    const char* dlsym_error = dlerror();
    if (dlsym_error) {
        fprintf(stderr, "[ERROR] Cannot load symbol GetCAInterface: %s\n", dlsym_error);
        dlclose(handle);
        return EXIT_FAILURE;
    }
    fprintf(stderr, "[TEST] ✓ GetCAInterface symbol found\n");
    
    // Call the entry point
    eslapi::CAInterface* ca_interface = GetCAInterface();
    if (!ca_interface) {
        fprintf(stderr, "[ERROR] GetCAInterface() returned nullptr\n");
        dlclose(handle);
        return EXIT_FAILURE;
    }
    fprintf(stderr, "[TEST] ✓ GetCAInterface() returned valid interface\n");
    
    fprintf(stderr, "[TEST] ✓✓✓ PLUGIN VERIFICATION SUCCESSFUL ✓✓✓\n");
    
    dlclose(handle);
    return EXIT_SUCCESS;
}
