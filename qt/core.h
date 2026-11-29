#pragma once
#include <cstdint>
#include <cstddef>
extern "C" {
using EntryCallback = void (*)(void*,const char16_t*,uint32_t,uint64_t,int64_t);
using ContinueCallback = int32_t (*)(void*);
uint32_t rf_drives();
int32_t rf_disk_free(const char16_t*,uint64_t*);
int32_t rf_list(const char16_t*,int32_t,EntryCallback,ContinueCallback,void*,char16_t*,size_t);
int32_t rf_operation(uint32_t,const char16_t*,const char16_t*,char16_t*,size_t);
}
