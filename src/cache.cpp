//========================================================//
//  cache.c                                               //
//  Source file for the Cache Simulator                   //
//                                                        //
//  Implement the I-cache, D-Cache and L2-cache as        //
//  described in the README                               //
//========================================================//

#include "cache.hpp"
#include <vector>
#include <unordered_set>

//
// TODO:Student Information
//
const char *studentName = "NAME";
const char *studentID   = "PID";
const char *email       = "EMAIL";

//------------------------------------//
//        Cache Configuration         //
//------------------------------------//

uint32_t icacheSets;      // Number of sets in the I$
uint32_t icacheAssoc;     // Associativity of the I$
uint32_t icacheBlocksize; // Blocksize of the I$
uint32_t icacheHitTime;   // Hit Time of the I$

uint32_t dcacheSets;      // Number of sets in the D$
uint32_t dcacheAssoc;     // Associativity of the D$
uint32_t dcacheBlocksize; // Blocksize of the D$
uint32_t dcacheHitTime;   // Hit Time of the D$

uint32_t l2cacheSets;     // Number of sets in the L2$
uint32_t l2cacheAssoc;    // Associativity of the L2$
uint32_t l2cacheBlocksize;// Blocksize of the L2$
uint32_t l2cacheHitTime;  // Hit Time of the L2$
uint32_t inclusive;       // Indicates if the L2 is inclusive

uint32_t prefetch;        // Indicate if prefetching is enabled

uint32_t memspeed;        // Latency of Main Memory

//------------------------------------//
//          Cache Statistics          //
//------------------------------------//

uint64_t icacheRefs;       // I$ references
uint64_t icacheMisses;     // I$ misses
uint64_t icachePenalties;  // I$ penalties

uint64_t dcacheRefs;       // D$ references
uint64_t dcacheMisses;     // D$ misses
uint64_t dcachePenalties;  // D$ penalties

uint64_t l2cacheRefs;      // L2$ references
uint64_t l2cacheMisses;    // L2$ misses
uint64_t l2cachePenalties; // L2$ penalties

uint64_t compulsory_miss;  // Compulsory misses on all caches
uint64_t other_miss;       // Other misses (Conflict / Capacity miss) on all caches

//------------------------------------//
//        Cache Data Structures       //
//------------------------------------//

//
//TODO: Add your Cache data structures here
//

//There should be a dynamically allocated array of the structs defined here, one for I-cache and one for D-cache
//Each struct instance should consist of the tag (what start address is in the block?), the valid bit, the dirty bit
// and the LRU (say) counter, which wil increment for every way that is younger than the hit OR
//in case of a miss, increment every other counter except the oldest set way, whose coutner will be set to 0


typedef struct {
  uint64_t u64TableAddr; // (addr/blockSize)%(PREFETCH_TABLE_SZ)
  uint64_t u64TagAddr; //start address of the block to be prefetched 
}st_CachePrefetchTable;

typedef struct {
  uint64_t u64TableAddr; // (pc)%(PREFETCH_TABLE_SZ)
  uint64_t u64PrevAddr; // previous data cache access address (updated during dcache access)
  int64_t i64AddrInterval; //interval address at which next address access should be expected (updated during dcache access)
}st_dcachePrefetchTable;

uint64_t u64IcachePrevTag = 0;
uint64_t u64DcachePrevPC = 0;
bool isPrefetch = false;
std::vector<st_CacheWay> icache;
std::vector<st_CacheWay> dcache;
std::vector<st_CacheWay> l2cache;
std::vector<st_CachePrefetchTable> icachePrefetchTable;
std::vector<st_dcachePrefetchTable> dcachePrefetchTable;

std::unordered_set<uint64_t> icacheusedtags;
std::unordered_set<uint64_t> dcacheusedtags;
std::unordered_set<uint64_t> l2cacheusedtags;
//------------------------------------//
//          Cache Functions           //
//------------------------------------//

// Initialize the Cache Hierarchy
//
void
init_cache()
{
  // Initialize cache stats
  icacheRefs        = 0;
  icacheMisses      = 0;
  icachePenalties   = 0;
  dcacheRefs        = 0;
  dcacheMisses      = 0;
  dcachePenalties   = 0;
  l2cacheRefs       = 0;
  l2cacheMisses     = 0;
  l2cachePenalties  = 0;

  compulsory_miss = 0;
  other_miss = 0;
  
  //
  //TODO: Initialize Cache Simulator Data Structures
  //
  int icacheSize = icacheSets * icacheAssoc;
  icache.resize(icacheSize); //One struct instance for each way of each set
  std::fill(icache.begin(),icache.end(), (st_CacheWay){0, (uint8_t)(icacheAssoc-1), false});
  
  int dcacheSize = dcacheSets * dcacheAssoc; 
  dcache.resize(dcacheSize); 
  std::fill(dcache.begin(),dcache.end(), (st_CacheWay){0, (uint8_t)(dcacheAssoc-1), false});
  
  int l2cacheSize = l2cacheSets * l2cacheAssoc; 
  l2cache.resize(l2cacheSize); 
  std::fill(l2cache.begin(),l2cache.end(), (st_CacheWay){0, (uint8_t)(l2cacheAssoc-1), false});

  icachePrefetchTable.reserve( (PREFETCH_TABLE_SZ) ); //No need for this to be dynamically allocated, just cleaner this way
}

// Clean Up the Cache Hierarchy
//
void
clean_cache()
{
  //
  //TODO: Clean Up Cache Simulator Data Structures
  //
}

uint32_t u32_commonCacheAccess(uint32_t addr, uint32_t u32BlockSize, uint32_t u32cacheSets, uint32_t u32cacheAssoc,
                               uint32_t u32CacheHitTime, std::vector<st_CacheWay>& cache, u32_cacheAccessFun nextLvlDownAccess,
                               std::unordered_set<uint64_t> &usedtagsset
                              )

{
  bool hit = false;
  uint64_t u64AddrSetIdx = (addr/u32BlockSize)%u32cacheSets;
  uint64_t u64ExpTag = (addr/u32BlockSize)*u32BlockSize;
  uint64_t u64StartIdx = u64AddrSetIdx*u32cacheAssoc;
  uint64_t u64FinalIdx = u64StartIdx + u32cacheAssoc - 1;
  uint64_t u64OldestWayIdx = u64StartIdx; 

  for(uint64_t i = u64StartIdx; i <= u64FinalIdx; i++)
  { 
    //Get the oldest way. Ideally, should just check for u8LruAge being equal to "u32cacheAssoc - 1", but priming logic will need to be written, else initialization 
    //of all LRU ages would need to be to "u32cacheAssoc - 1" 
    if( (cache[i].u8LruAge == u32cacheAssoc - 1) || !(cache[i].bValid) ) u64OldestWayIdx = i;

    hit = (cache[i].u64Tag == u64ExpTag) && (cache[i].bValid); //We're iterating over all the ways. Turns true if the current way matches
    bool miss = !hit && (i == u64FinalIdx); //is false until we hit the final way of the set
    if(hit || miss) 
    {
      //If it's a miss, reset the age of the oldest way. If a hit, reset the age of the hit way
      uint64_t u64CompIdx = miss ? u64OldestWayIdx : i;  

      //In order to implement LRU, once there is a hit, age up all ways younger than the hit one by one
      for(uint64_t j = u64StartIdx; j <= u64FinalIdx; j++)
      {
        if ( ((cache[j].u8LruAge) < (cache[u64CompIdx].u8LruAge)) && cache[j].bValid )
        {
          cache[j].u8LruAge++;
        }
      }
      cache[u64CompIdx].u8LruAge = 0;
      break;
    }
  }

  
  if(hit) return u32CacheHitTime;
  else
  {
    //Track compulsory and other misses
    if(!isPrefetch) //Not counted for prefetching
    {
      if(usedtagsset.find(u64AddrSetIdx) != usedtagsset.end())
      {
        other_miss++;
      }
      else 
      {
        usedtagsset.insert(u64AddrSetIdx);
        compulsory_miss++;
      }
    }
    
    //In inclusive caches, whatever is in the upper L1 cache also has to be in the lower cache
    //in this case, when something is evicted from the L2 cache, it also needs to be evicted from L1
    if(inclusive && cache[u64OldestWayIdx].bValid)
    {
      //Evict the same address from the icache and dcache if present
      //If invoked for icache and dcache, you won't find it anyways
      evictfromicache((uint32_t)cache[u64OldestWayIdx].u64Tag);
      evictfromdcache((uint32_t)cache[u64OldestWayIdx].u64Tag);
    }
    cache[u64OldestWayIdx].u64Tag = u64ExpTag;
    cache[u64OldestWayIdx].bValid = true;

    if(nextLvlDownAccess != 0) return (u32CacheHitTime + nextLvlDownAccess(addr));
    else return (memspeed + u32CacheHitTime);
  }
}

void evictfromicache(uint32_t addr)
{
  bool hit = false;
  uint64_t u64AddrSetIdx = (addr/icacheBlocksize)%icacheSets;
  uint64_t u64ExpTag = (addr/icacheBlocksize)*icacheBlocksize;
  uint64_t u64StartIdx = u64AddrSetIdx*icacheAssoc;
  uint64_t u64FinalIdx = u64StartIdx + icacheAssoc - 1;
  uint64_t u64OldestWayIdx = u64StartIdx;

  for(uint64_t i = u64StartIdx; i <= u64FinalIdx; i++)
  {
    //When something is invalidated, what should its new age be?
    //It should be the max age, ideally, and everything that was older than it 
    //should be aged down

    hit = (icache[i].u64Tag == u64ExpTag) && (icache[i].bValid); //We're iterating over all the ways. Turns true if the current way matches
    if(hit) 
    {  
      for(uint64_t j = u64StartIdx; j <= u64FinalIdx; j++)
      {
        if ( ((icache[j].u8LruAge) > (icache[i].u8LruAge)) && icache[j].bValid )
        {
          icache[j].u8LruAge--;
        }
      }
      icache[i].u8LruAge = icacheAssoc - 1;
      icache[i].bValid = false;
      break;
    }
  }
}

void evictfromdcache(uint32_t addr)
{
  bool hit = false;
  uint64_t u64AddrSetIdx = (addr/dcacheBlocksize)%dcacheSets;
  uint64_t u64ExpTag = (addr/dcacheBlocksize)*dcacheBlocksize;
  uint64_t u64StartIdx = u64AddrSetIdx*dcacheAssoc;
  uint64_t u64FinalIdx = u64StartIdx + dcacheAssoc - 1;
  uint64_t u64OldestWayIdx = u64StartIdx;

  for(uint64_t i = u64StartIdx; i <= u64FinalIdx; i++)
  {
    //When something is invalidated, what should its new age be?
    //It should be the max age, ideally, and everything that was older than it 
    //should be aged down

    hit = (dcache[i].u64Tag == u64ExpTag) && (dcache[i].bValid); //We're iterating over all the ways. Turns true if the current way matches
    if(hit) 
    {  
      for(uint64_t j = u64StartIdx; j <= u64FinalIdx; j++)
      {
        if ( ((dcache[j].u8LruAge) > (dcache[i].u8LruAge)) && dcache[j].bValid )
        {
          dcache[j].u8LruAge--;
        }
      }
      dcache[i].u8LruAge = dcacheAssoc - 1;
      dcache[i].bValid = false;
      break;
    }
  }
}
 

void updateicachePrefetchTable(uint32_t currAddr)
{
  //Update the address stored in the prefetch table if the current address is in neither of 1. the same block 2. the next block (naive prefetching strategy)
  currAddr = (currAddr/icacheBlocksize)*icacheBlocksize;
 

  if( (u64IcachePrevTag != currAddr) && (currAddr != (u64IcachePrevTag + icacheBlocksize))) 
  {
    //The block is not the same as the previous address or the block after the previous address, push it into the buffer
    bool found = false;
    uint64_t u64PrevTagTableAddr = (u64IcachePrevTag/icacheBlocksize)%PREFETCH_TABLE_SZ;

    for(auto& savedAddr : icachePrefetchTable)
    {
      if(savedAddr.u64TableAddr == u64PrevTagTableAddr) 
      {
        found = true;
        savedAddr.u64TagAddr = currAddr;
        break;
      }
    }
    if(!found)
    {
      st_CachePrefetchTable temp;
      temp.u64TableAddr = u64PrevTagTableAddr;
      temp.u64TagAddr = currAddr;
      icachePrefetchTable.push_back(temp);
    }
  }
  u64IcachePrevTag = currAddr;  
}


/*typedef struct {
  uint64_t u64TableAddr; // (pc)%(PREFETCH_TABLE_SZ)
  uint64_t u64PrevAddr; // previous data cache access address (updated during dcache access)
  int64_t i64AddrInterval; //interval address at which next address access should be expected (updated during dcache access)
}st_dcachePrefetchTable; */

void updatedcachePrefetchTable(uint32_t pc, uint32_t currAddr)
{
  //If the PC entry is present in data cache, update it with the interval between addresses
  bool found = false;
  uint64_t u64TableAddr = pc%PREFETCH_TABLE_SZ;

  for(auto& savedAddr : dcachePrefetchTable)
  {
    if(savedAddr.u64TableAddr == u64TableAddr) 
    {
      found = true;
      savedAddr.i64AddrInterval = currAddr - savedAddr.u64PrevAddr;
      savedAddr.u64PrevAddr = currAddr;
      break;
    }
  }
  if(!found)
  {
    st_dcachePrefetchTable temp;
    temp.u64TableAddr = u64TableAddr;
    temp.u64PrevAddr = currAddr;
    temp.i64AddrInterval = dcacheBlocksize; //If this is the first time we're filling the table, just assume the interval is one block, so that it will follow naive fetching strategy
    dcachePrefetchTable.push_back(temp);
  }  
}

// Perform a memory access through the icache interface for the address 'addr'
// Return the access time for the memory operation
uint32_t icache_access(uint32_t addr)
{
  icacheRefs++;
  uint32_t time = u32_commonCacheAccess(addr, icacheBlocksize, icacheSets, icacheAssoc, icacheHitTime, icache, l2cache_access, icacheusedtags);
  if((time != icacheHitTime)  && !isPrefetch) {
    icacheMisses++;
    icachePenalties += time-icacheHitTime;
  }
  return time;
}

// Perform a memory access through the dcache interface for the address 'addr'
// Return the access time for the memory operation
//
uint32_t dcache_access(uint32_t addr)
{
  dcacheRefs++;
  uint32_t time = u32_commonCacheAccess(addr, dcacheBlocksize, dcacheSets, dcacheAssoc, dcacheHitTime, dcache, l2cache_access, dcacheusedtags);
  if((time != dcacheHitTime) && !isPrefetch) {
    dcacheMisses++;
    dcachePenalties += time-dcacheHitTime;
  }
  return time;
}

// Perform a memory access to the l2cache for the address 'addr'
// Return the access time for the memory operation
//
uint32_t l2cache_access(uint32_t addr)
{
  if(!isPrefetch) l2cacheRefs++;
  uint32_t time = u32_commonCacheAccess(addr, l2cacheBlocksize, l2cacheSets, l2cacheAssoc, l2cacheHitTime, l2cache, 0, l2cacheusedtags);
  if((time != l2cacheHitTime) && !isPrefetch) {
    l2cacheMisses++;
    l2cachePenalties += time-l2cacheHitTime;
  }
  return time;
}

// Predict an address to prefetch on icache with the information of last icache access:
// 'pc':     Program Counter of the instruction of last icache access
// 'addr':   Accessed Address of last icache access
// 'r_or_w': Read/Write of last icache access
uint32_t icache_prefetch_addr(uint32_t pc, uint32_t addr, char r_or_w)
{
  
  //updateicachePrefetchTable(addr); //Update the prefetching reference table 
  uint64_t prefetchAddr = addr + icacheBlocksize; // Next line prefetching
  /*uint64_t queriedTableAddr = (addr/icacheBlocksize)%PREFETCH_TABLE_SZ;

  for(const auto& savedAddr : icachePrefetchTable)
  {
    if(savedAddr.u64TableAddr == queriedTableAddr) 
    {
      prefetchAddr = savedAddr.u64TagAddr;
      break;
    }
  }*/
  return prefetchAddr; 
}

// Predict an address to prefetch on dcache with the information of last dcache access:
// 'pc':     Program Counter of the instruction of last dcache access
// 'addr':   Accessed Address of last dcache access
// 'r_or_w': Read/Write of last dcache access
uint32_t dcache_prefetch_addr(uint32_t pc, uint32_t addr, char r_or_w)
{
  //updatedcachePrefetchTable(pc, addr); //Update the prefetching reference table 
  uint64_t prefetchAddr = addr + dcacheBlocksize; // Next line prefetching
  /*uint64_t queriedTableAddr = (pc)%PREFETCH_TABLE_SZ;

  for(const auto& savedAddr : dcachePrefetchTable)
  {
    if(savedAddr.u64TableAddr == queriedTableAddr) 
    {
      prefetchAddr = savedAddr.u64PrevAddr + savedAddr.i64AddrInterval;
      break;
    }
  }*/
  return prefetchAddr; 
  //Strategy: If the PC address is in the table, return the address equal to the queried address + the interval of the address
  //When accessing dcache the next time, check the interval of the new dcache access with the last address that accessed the dcache, both of which will be stored in the prefetch table. 
  //Store the last dcache access address and the interval in the table at the current PC
}

// Perform a prefetch operation to I$ for the address 'addr'
void icache_prefetch(uint32_t addr)
{
  isPrefetch = true;
  //Just do an icache access, but don't let it update the prefetching table (pass 0 for prefetching function). 
  //Also the timing for this won't be counted, so void the function return
  (void) u32_commonCacheAccess(addr, icacheBlocksize, icacheSets, icacheAssoc, icacheHitTime, icache, l2cache_access, icacheusedtags);
  isPrefetch = false;
}

// Perform a prefetch operation to D$ for the address 'addr'
void dcache_prefetch(uint32_t addr)
{
  isPrefetch = true;
  //Just do a dcache access, but don't let it update the prefetching table (pass 0 for prefetching function). 
  //Also the timing for this won't be counted, so void the function return
  (void) u32_commonCacheAccess(addr, dcacheBlocksize, dcacheSets, dcacheAssoc, dcacheHitTime, dcache, l2cache_access, dcacheusedtags);
  isPrefetch = false;
}
