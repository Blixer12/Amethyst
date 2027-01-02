#include "JobSystem.h"

#include "Core/FThread.h"
#include "Core/FMutex.h"
#include "Core/Memory.h"
#include "Core/Logger.h"
#include "Containers/RingQueue.h"

typedef struct JobThread {
    UInt8 Index;
    FThread Thread;
    JobInfo Info;
    // A mutex to guard access to this thread's info.
    FMutex InfoMutex;

    // The types of jobs this thread can handle.
    UInt32 TypeMask;
} JobThread;

typedef struct JobResultEntry {
    UInt16 ID;
    PFN_JobOnComplete Callback;
    UInt32 ParamSize;
    void* Params;
} JobResultEntry;

// The max number of job results that can be stored at once.
constexpr UInt16 MaxJobResults = 512;

typedef struct JobSystemState {
    Bool8 Running;
    UInt8 ThreadCount;
    JobThread JobThreads[32];

    RingQueue LowPriorityQueue;
    RingQueue NormalPriorityQueue;
    RingQueue HighPriorityQueue;

    // Mutexes for each queue, since a job could be kicked off from another job (thread).
    FMutex LowPriQueueMutex;
    FMutex NormalPriQueueMutex;
    FMutex HighPriQueueMutex;

    JobResultEntry PendingResults[MaxJobResults];
    FMutex ResultMutex;
    // A mutex for the result array
} JobSystemState;

static JobSystemState* StatePtr;

static void StoreResult(PFN_JobOnComplete Callback, UInt32 ParamSize, void* Params) {
    // Create the new entry.
    JobResultEntry Entry;
    Entry.ID = InvalidIDUInt16;
    Entry.ParamSize = ParamSize;
    Entry.Callback = Callback;
    if (Entry.ParamSize > 0) {
        // Take a copy, as the job is destroyed after this.
        Entry.Params = FMAllocate(ParamSize, MEMORY_TAG_JOB);
        FMCopyMemory(Entry.Params, Params, ParamSize);
    } else {
        Entry.Params = 0;
    }

    // Lock, find a free space, store, unlock.
    if (!FMutexLock(&StatePtr->ResultMutex)) {
        FLERROR("Failed to obtain mutex lock for storing a result! Result storage may be corrupted.");
    }
    for (UInt16 i = 0; i < MaxJobResults; ++i) {
        if (StatePtr->PendingResults[i].ID == InvalidIDUInt16) {
            StatePtr->PendingResults[i] = Entry;
            StatePtr->PendingResults[i].ID = i;
            break;
        }
    }
    if (!FMutexUnlock(&StatePtr->ResultMutex)) {
        FLERROR("Failed to release mutex lock for result storage, storage may be corrupted.");
    }
}

static UInt32 JobThreadRun(void* Params) {
    UInt32 Index = *(UInt32*)Params;
    JobThread* Thread = &StatePtr->JobThreads[Index];
    UInt64 ThreadId = Thread->Thread.ThreadId;
    FLTRACE("Starting job thread #%i (id=%#x, type=%#x).", Thread->Index, ThreadId, Thread->TypeMask);

    // A mutex to lock info for this thread.
    if (!FMutexCreate(&Thread->InfoMutex)) {
        FLERROR("Failed to create job thread mutex! Aborting thread.");
        return 0;
    }

    // Run forever, waiting for jobs.
    while (true) {
        if (!StatePtr || !StatePtr->Running || !Thread) {
            break;
        }

        // Lock and grab a copy of the info
        if (!FMutexLock(&Thread->InfoMutex)) {
            FLERROR("Failed to obtain lock on job thread mutex!");
        }
        JobInfo Info = Thread->Info;
        if (!FMutexUnlock(&Thread->InfoMutex)) {
            FLERROR("Failed to release lock on job thread mutex!");
        }

        if (Info.EntryPoint) {
            Bool8 Result = Info.EntryPoint(Info.ParamData, Info.ResultData);

            // Store the result to be executed on the main thread later.
            // Note that StoreResult takes a copy of the ResultData
            // so it does not have to be held onto by this thread any longer.
            if (Result && Info.OnSuccess) {
                StoreResult(Info.OnSuccess, Info.ResultDataSize, Info.ResultData);
            } else if (!Result && Info.OnFail) {
                StoreResult(Info.OnFail, Info.ResultDataSize, Info.ResultData);
            }

            // Clear the param data and result data.
            if (Info.ParamData) {
                FMFree(Info.ParamData, Info.ParamDataSize, MEMORY_TAG_JOB);
            }
            if (Info.ResultData) {
                FMFree(Info.ResultData, Info.ResultDataSize, MEMORY_TAG_JOB);
            }

            // Lock and reset the thread's info object
            if (!FMutexLock(&Thread->InfoMutex)) {
                FLERROR("Failed to obtain lock on job thread mutex!");
            }
            FMZeroMemory(&Thread->Info, sizeof(JobInfo));
            if (!FMutexUnlock(&Thread->InfoMutex)) {
                FLERROR("Failed to release lock on job thread mutex!");
            }
        }

        if (StatePtr->Running) {
            // TODO: Should probably find a better way to do this, such as sleeping until
            // a request comes through for a new job.
            FThreadSleep(&Thread->Thread, 10);
        } else {
            break;
        }
    }

    // Destroy the mutex for this thread.
    FMutexDestroy(&Thread->InfoMutex);
    return 1;
}

Bool8 JobSystemInitialize(UInt64* JobSystemMemoryRequirement, void* State, UInt8 JobThreadCount, UInt32 TypeMasks[]) {
    *JobSystemMemoryRequirement = sizeof(JobSystemState);
    if (State == 0) {
        return true;
    }

    FMZeroMemory(State, sizeof(JobSystemState));

    StatePtr = State;
    StatePtr->Running = true;

    RingQueueCreate(sizeof(JobInfo), 1024, 0, &StatePtr->LowPriorityQueue);
    RingQueueCreate(sizeof(JobInfo), 1024, 0, &StatePtr->NormalPriorityQueue);
    RingQueueCreate(sizeof(JobInfo), 1024, 0, &StatePtr->HighPriorityQueue);
    StatePtr->ThreadCount = JobThreadCount;

    // Invalidate all result slots
    for (UInt16 i = 0; i < MaxJobResults; ++i) {
        StatePtr->PendingResults[i].ID = InvalidIDUInt16;
    }

    FLDEBUG("Main thread id is: %#x", GetThreadID());

    FLDEBUG("Spawning %i job threads.", StatePtr->ThreadCount);

    for (UInt8 i = 0; i < StatePtr->ThreadCount; ++i) {
        StatePtr->JobThreads[i].Index = i;
        StatePtr->JobThreads[i].TypeMask = TypeMasks[i];
        if (!FThreadCreate(JobThreadRun, &StatePtr->JobThreads[i].Index, false, &StatePtr->JobThreads[i].Thread)) {
            FLFATAL("OS Error in creating job thread. Application cannot continue.");
            return false;
        }
        FMZeroMemory(&StatePtr->JobThreads[i].Info, sizeof(JobInfo));
    }

    // Create needed mutexes
    if (!FMutexCreate(&StatePtr->ResultMutex)) {
        FLERROR("Failed to create result mutex!.");
        return false;
    }
    if (!FMutexCreate(&StatePtr->LowPriQueueMutex)) {
        FLERROR("Failed to create low priority queue mutex!.");
        return false;
    }
    if (!FMutexCreate(&StatePtr->NormalPriQueueMutex)) {
        FLERROR("Failed to create normal priority queue mutex!.");
        return false;
    }
    if (!FMutexCreate(&StatePtr->HighPriQueueMutex)) {
        FLERROR("Failed to create high priority queue mutex!.");
        return false;
    }

    return true;
}

void JobSystemShutdown(void* State) {
    (void)State;
    if (StatePtr) {
        StatePtr->Running = false;

        UInt64 ThreadCount = StatePtr->ThreadCount;

        // Check for a free thread first.
        for (UInt8 i = 0; i < ThreadCount; ++i) {
            FThreadDestroy(&StatePtr->JobThreads[i].Thread);
        }
        RingQueueDestroy(&StatePtr->LowPriorityQueue);
        RingQueueDestroy(&StatePtr->NormalPriorityQueue);
        RingQueueDestroy(&StatePtr->HighPriorityQueue);

        // Destroy mutexes
        FMutexDestroy(&StatePtr->ResultMutex);
        FMutexDestroy(&StatePtr->LowPriQueueMutex);
        FMutexDestroy(&StatePtr->NormalPriQueueMutex);
        FMutexDestroy(&StatePtr->HighPriQueueMutex);

        StatePtr = 0;
    }
}

static void ProcessQueue(RingQueue* Queue, FMutex* QueueMutex) {
    UInt64 ThreadCount = StatePtr->ThreadCount;

    // Check for a free thread first.
    while (Queue->Length > 0) {
        JobInfo Info;
        if (!RingQueuePeek(Queue, &Info)) {
            break;
        }

        Bool8 ThreadFound = false;
        for (UInt8 i = 0; i < ThreadCount; ++i) {
            JobThread* Thread = &StatePtr->JobThreads[i];
            if ((Thread->TypeMask & Info.Type) == 0) {
                continue;
            }

            // Check that the job thread can handle the job type.
            if (!FMutexLock(&Thread->InfoMutex)) {
                FLERROR("Failed to obtain lock on job thread mutex!");
            }
            if (!Thread->Info.EntryPoint) {
                // Make sure to remove the entry from the queue.
                if (!FMutexLock(QueueMutex)) {
                    FLERROR("Failed to obtain lock on queue mutex!");
                }
                RingQueueDequeue(Queue, &Info);
                if (!FMutexUnlock(QueueMutex)) {
                    FLERROR("Failed to release lock on queue mutex!");
                }
                Thread->Info = Info;
                FLTRACE("Assigning job to thread: %u", Thread->Index);
                ThreadFound = true;
            }
            if (!FMutexUnlock(&Thread->InfoMutex)) {
                FLERROR("Failed to release lock on job thread mutex!");
            }

            // Break after unlocking if an available thread was found.
            if (ThreadFound) {
                break;
            }
        }

        // This means all of the threads are currently handling a job,
        // So wait until the next update and try again.
        if (!ThreadFound) {
            break;
        }
    }
}

void JobSystemUpdate() {
    if (!StatePtr || !StatePtr->Running) {
        return;
    }

    ProcessQueue(&StatePtr->HighPriorityQueue, &StatePtr->HighPriQueueMutex);
    ProcessQueue(&StatePtr->NormalPriorityQueue, &StatePtr->NormalPriQueueMutex);
    ProcessQueue(&StatePtr->LowPriorityQueue, &StatePtr->LowPriQueueMutex);

    // Process pending results.
    for (UInt16 i = 0; i < MaxJobResults; ++i) {
        // Lock and take a copy, unlock.
        if (!FMutexLock(&StatePtr->ResultMutex)) {
            FLERROR("Failed to obtain lock on result mutex!");
        }
        JobResultEntry Entry = StatePtr->PendingResults[i];
        if (!FMutexUnlock(&StatePtr->ResultMutex)) {
            FLERROR("Failed to release lock on result mutex!");
        }

        if (Entry.ID != InvalidIDUInt16) {
            // Execute the callback.
            Entry.Callback(Entry.Params);

            if (Entry.Params) {
                FMFree(Entry.Params, Entry.ParamSize, MEMORY_TAG_JOB);
            }

            // Lock actual entry, invalidate and clear it
            if (!FMutexLock(&StatePtr->ResultMutex)) {
                FLERROR("Failed to obtain lock on result mutex!");
            }
            FMZeroMemory(&StatePtr->PendingResults[i], sizeof(JobResultEntry));
            StatePtr->PendingResults[i].ID = InvalidIDUInt16;
            if (!FMutexUnlock(&StatePtr->ResultMutex)) {
                FLERROR("Failed to release lock on result mutex!");
            }
        }
    }
}

void JobSystemSubmit(JobInfo Info) {
    UInt64 ThreadCount = StatePtr->ThreadCount;
    RingQueue* Queue = &StatePtr->NormalPriorityQueue;
    FMutex* QueueMutex = &StatePtr->NormalPriQueueMutex;

    // If the job is high priority, try to kick it off immediately.
    if (Info.Priority == JOB_PRIORITY_HIGH) {
        Queue = &StatePtr->HighPriorityQueue;
        QueueMutex = &StatePtr->HighPriQueueMutex;

        // Check for a free thread that supports the job type first.
        for (UInt8 i = 0; i < ThreadCount; ++i) {
            JobThread* Thread = &StatePtr->JobThreads[i];
            if (StatePtr->JobThreads[i].TypeMask & Info.Type) {
                Bool8 Found = false;
                if (!FMutexLock(&Thread->InfoMutex)) {
                    FLERROR("Failed to obtain lock on job thread mutex!");
                }
                if (!StatePtr->JobThreads[i].Info.EntryPoint) {
                    FLTRACE("Job immediately submitted on thread %i", StatePtr->JobThreads[i].Index);
                    StatePtr->JobThreads[i].Info = Info;
                    Found = true;
                }
                if (!FMutexUnlock(&Thread->InfoMutex)) {
                    FLERROR("Failed to release lock on job thread mutex!");
                }
                if (Found) {
                    return;
                }
            }
        }
    }

    // If this point is reached, all threads are busy (if high) or it can wait a frame.
    // Add to the queue and try again next cycle.
    if (Info.Priority == JOB_PRIORITY_LOW) {
        Queue = &StatePtr->LowPriorityQueue;
        QueueMutex = &StatePtr->LowPriQueueMutex;
    }

    // NOTE: Locking here in case the job is submitted from another job/thread.
    if (!FMutexLock(QueueMutex)) {
        FLERROR("Failed to obtain lock on queue mutex!");
    }
    RingQueueEnqueue(Queue, &Info);
    if (!FMutexUnlock(QueueMutex)) {
        FLERROR("Failed to release lock on queue mutex!");
    }
    FLTRACE("Job queued.");
}

JobInfo JobCreate(PFN_JobStart EntryPoint, PFN_JobOnComplete OnSuccess, PFN_JobOnComplete OnFail, void* ParamData, UInt32 ParamDataSize, UInt32 ResultDataSize) {
    return JobCreatePriority(EntryPoint, OnSuccess, OnFail, ParamData, ParamDataSize, ResultDataSize, JOB_TYPE_GENERAL, JOB_PRIORITY_NORMAL);
}

JobInfo JobCreateType(PFN_JobStart EntryPoint, PFN_JobOnComplete OnSuccess, PFN_JobOnComplete OnFail, void* ParamData, UInt32 ParamDataSize, UInt32 ResultDataSize, JobType Type) {
    return JobCreatePriority(EntryPoint, OnSuccess, OnFail, ParamData, ParamDataSize, ResultDataSize, Type, JOB_PRIORITY_NORMAL);
}

JobInfo JobCreatePriority(PFN_JobStart EntryPoint, PFN_JobOnComplete OnSuccess, PFN_JobOnComplete OnFail, void* ParamData, UInt32 ParamDataSize, UInt32 ResultDataSize, JobType Type, JobPriority Priority) {
    JobInfo Job;
    Job.EntryPoint = EntryPoint;
    Job.OnSuccess = OnSuccess;
    Job.OnFail = OnFail;
    Job.Type = Type;
    Job.Priority = Priority;

    Job.ParamDataSize = ParamDataSize;
    if (ParamDataSize) {
        Job.ParamData = FMAllocate(ParamDataSize, MEMORY_TAG_JOB);
        FMCopyMemory(Job.ParamData, ParamData, ParamDataSize);
    } else {
        Job.ParamData = 0;
    }

    Job.ResultDataSize = ResultDataSize;
    if (ResultDataSize) {
        Job.ResultData = FMAllocate(ResultDataSize, MEMORY_TAG_JOB);
    } else {
        Job.ResultData = 0;
    }

    return Job;
}