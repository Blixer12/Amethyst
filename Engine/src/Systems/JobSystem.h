#pragma once

#include "Defines.h"

/** @brief A function pointer definition for jobs. */
typedef Bool8 (*PFN_JobStart)(void*, void*);

/** @brief A function pointer definition for completion of a job. */
typedef void (*PFN_JobOnComplete)(void*);

/** @brief Describes a type of job. */
typedef enum JobType {
    /**
     * @brief A general job that does not have any specific thread requirements.
     * This means it matters little which job thread this job runs on.
     */
    JOB_TYPE_GENERAL = 0x02,

    /**
     * @brief A resource loading job. Resources should always load on the same thread
     * to avoid potential disk thrashing.
     */
    JOB_TYPE_RESOURCE_LOAD = 0x04,

    /**
     * @brief Jobs using GPU resources should be bound to a thread using this job type. Multithreaded
     * renderers will use a specific job thread, and this type of job will run on that thread.
     * For single-threaded renderers, this will be on the main thread.
     */
    JOB_TYPE_GPU_RESOURCE = 0x08,
} JobType;

/**
 * @brief Determines which job queue a job uses. The high-priority queue is always
 * exhausted first before processing the normal-priority queue, which must also
 * be exhausted before processing the low-priority queue.
 */
typedef enum JobPriority {
    /** @brief The lowest-priority job, used for things that can wait to be done if need be, such as log flushing. */
    JOB_PRIORITY_LOW,
    /** @brief A normal-priority job. Should be used for medium-priority tasks such as loading assets. */
    JOB_PRIORITY_NORMAL,
    /** @brief The highest-priority job. Should be used sparingly, and only for time-critical operations. */
    JOB_PRIORITY_HIGH
} JobPriority;

/**
 * @brief Describes a job to be run.
 */
typedef struct JobInfo {
    /** @brief The type of job. Used to determine which thread the job executes on. */
    JobType Type;

    /** @brief The priority of this job. Higher priority jobs obviously run sooner. */
    JobPriority Priority;

    /** @brief A function pointer to be invoked when the job starts. Required. */
    PFN_JobStart EntryPoint;

    /** @brief A function pointer to be invoked when the job successfully completes. Optional. */
    PFN_JobOnComplete OnSuccess;

    /** @brief A function pointer to be invoked when the job successfully fails. Optional. */
    PFN_JobOnComplete OnFail;

    /** @brief Data to be passed to the entry point upon execution. */
    void* ParamData;

    /** @brief The size of the data passed to the job. */
    UInt32 ParamDataSize;

    /** @brief Data to be passed to the success/fail function upon execution, if exists. */
    void* ResultData;

    /** @brief The size of the data passed to the success/fail function. */
    UInt32 ResultDataSize;
} JobInfo;

/**
 * @brief Initializes the job system. Call once to retrieve JobSystemMemoryRequirement, passing 0 to State. Then
 * call a second time with allocated state memory block.
 * @param JobSystemMemoryRequirement A pointer to hold the memory required for the job system state in bytes.
 * @param State A block of memory to hold the state of the job system.
 * @param MaxJobThreadCount The maximum number of job threads to be spun up.
 * Should be no more than the number of cores on the CPU, minus one to account for the main thread.
 * @param TypeMasks A collection of type masks for each job thread. Must match MaxJobThreadCount.
 * @returns True if the job system started up successfully; otherwise false.
 */
Bool8 JobSystemInitialize(UInt64* JobSystemMemoryRequirement, void* State, UInt8 MaxJobThreadCount, UInt32 TypeMasks[]);

/**
 * @brief Shuts the job system down.
 */
void JobSystemShutdown(void* State);

/**
 * @brief Updates the job system. Should happen once an update cycle.
 */
void JobSystemUpdate();

/**
 * @brief Submits the provided job to be queued for execution.
 * @param Info The description of the job to be executed.
 */
FAPI void JobSystemSubmit(JobInfo Info);

/**
 * @brief Creates a new job with default type (Generic) and priority (Normal).
 * @param EntryPoint A pointer to a function to be invoked when the job starts. Required.
 * @param OnSuccess A pointer to a function to be invoked when the job completes successfully. Optional.
 * @param OnFail A pointer to a function to be invoked when the job fails. Optional.
 * @param ParamData Data to be passed to the entry point upon execution.
 * @param ParamDataSize The data to be passed on to EntryPoint callback. Pass 0 if not used.
 * @param ResultDataSize The size of result data to be passed on to success callback. Pass 0 if not used.
 * @returns The newly created job information to be submitted for execution.
 */
FAPI JobInfo JobCreate(PFN_JobStart EntryPoint, PFN_JobOnComplete OnSuccess, PFN_JobOnComplete OnFail, void* ParamData, UInt32 ParamDataSize, UInt32 ResultDataSize);

/**
 * @brief Creates a new job with default priority (Normal).
 * @param EntryPoint A pointer to a function to be invoked when the job starts. Required.
 * @param OnSuccess A pointer to a function to be invoked when the job completes successfully. Optional.
 * @param OnFail A pointer to a function to be invoked when the job fails. Optional.
 * @param ParamData Data to be passed to the entry point upon execution.
 * @param ParamDataSize The data to be passed on to EntryPoint callback. Pass 0 if not used.
 * @param ResultDataSize The size of result data to be passed on to success callback. Pass 0 if not used.
 * @param Type The type of job. Used to determine which thread the job executes on.
 * @returns The newly created job information to be submitted for execution.
 */
FAPI JobInfo JobCreateType(PFN_JobStart EntryPoint, PFN_JobOnComplete OnSuccess, PFN_JobOnComplete OnFail, void* ParamData, UInt32 ParamDataSize, UInt32 ResultDataSize, JobType Type);

/**
 * @brief Creates a new job with the provided priority.
 * @param EntryPoint A pointer to a function to be invoked when the job starts. Required.
 * @param OnSuccess A pointer to a function to be invoked when the job completes successfully. Optional.
 * @param OnFail A pointer to a function to be invoked when the job fails. Optional.
 * @param ParamData Data to be passed to the entry point upon execution.
 * @param ParamDataSize The data to be passed on to EntryPoint callback. Pass 0 if not used.
 * @param ResultDataSize The size of result data to be passed on to success callback. Pass 0 if not used.
 * @param Type The type of job. Used to determine which thread the job executes on.
 * @param Priority The priority of this job. Higher priority jobs obviously run sooner.
 * @returns The newly created job information to be submitted for execution.
 */
FAPI JobInfo JobCreatePriority(PFN_JobStart EntryPoint, PFN_JobOnComplete OnSuccess, PFN_JobOnComplete OnFail, void* ParamData, UInt32 ParamDataSize, UInt32 ResultDataSize, JobType Type, JobPriority Priority);