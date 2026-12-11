/*
 * SPDX-FileCopyrightText: Copyright (c) 2019 - 2024  NVIDIA CORPORATION & AFFILIATES. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause
 */

 // Exception handling code I am taking and editing from the Optix Starter code

#pragma once

#include <cuda_runtime_api.h>
#include <driver_types.h>
#include <optix.h>

#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

//------------------------------------------------------------------------------
//
// OptiX error-checking
//
//------------------------------------------------------------------------------

#define OPTIX_CHECK(call) \
  ::sutil::optixCheck(call, #call, __FILE__, __LINE__)

// This version of the log-check macro doesn't require the user do setup
// a log buffer and size variable in the surrounding context; rather the
// macro defines a log buffer and log size variable (LOG and LOG_SIZE)
// respectively that should be passed to the message being checked.
// E.g.:
//  OPTIX_CHECK_LOG2( optixProgramGroupCreate( ..., LOG, &LOG_SIZE, ... );
//
#define OPTIX_CHECK_LOG(call)                                                            \
  do {                                                                                   \
    char LOG[2048];                                                                      \
    size_t LOG_SIZE = sizeof(LOG);                                                       \
    ::sutil::optixCheckLog(call, LOG, sizeof(LOG), LOG_SIZE, #call, __FILE__, __LINE__); \
  } while (false)


//------------------------------------------------------------------------------
//
// CUDA error-checking
//
//------------------------------------------------------------------------------

#define CUDA_CHECK(call) ::sutil::cudaCheck(call, #call, __FILE__, __LINE__)

#define CUDA_SYNC_CHECK() ::sutil::cudaSyncCheck(__FILE__, __LINE__)

namespace sutil {

class Exception : public std::runtime_error
{
public:
  Exception(const char *msg)
    : std::runtime_error(msg)
  {
  }

  Exception(OptixResult res, const char *msg)
    : std::runtime_error(createMessage(res, msg).c_str())
  {
  }

private:
  std::string createMessage(OptixResult res, const char *msg)
  {
    std::ostringstream out;
    out << optixGetErrorName(res) << ": " << msg;
    return out.str();
  }
};

inline void optixCheck(OptixResult res, const char *call, const char *file, unsigned int line)
{
  if (res != OPTIX_SUCCESS) {
    std::stringstream ss;
    ss << "Optix call '" << call << "' failed: " << file << ':' << line << ")\n";
    throw Exception(res, ss.str().c_str());
  }
}

inline void optixCheckLog(OptixResult res,
  const char *log,
  size_t sizeof_log,
  size_t sizeof_log_returned,
  const char *call,
  const char *file,
  unsigned int line)
{
  if (res != OPTIX_SUCCESS) {
    std::stringstream ss;
    ss << "Optix call '" << call << "' failed: " << file << ':' << line << ")\nLog:\n"
       << log << (sizeof_log_returned > sizeof_log ? "<TRUNCATED>" : "") << '\n';
    throw Exception(res, ss.str().c_str());
  }
}


inline void cudaCheck(cudaError_t error, const char *call, const char *file, unsigned int line)
{
  if (error != cudaSuccess) {
    std::stringstream ss;
    ss << "CUDA call (" << call << " ) failed with error: '"
       << cudaGetErrorString(error) << "' (" << file << ":" << line << ")\n";
    throw Exception(ss.str().c_str());
  }
}

inline void cudaSyncCheck(const char *file, unsigned int line)
{
  cudaDeviceSynchronize();
  cudaError_t error = cudaGetLastError();
  if (error != cudaSuccess) {
    std::stringstream ss;
    ss << "CUDA error on synchronize with error '"
       << cudaGetErrorString(error) << "' (" << file << ":" << line << ")\n";
    throw Exception(ss.str().c_str());
  }
}

}// end namespace sutil