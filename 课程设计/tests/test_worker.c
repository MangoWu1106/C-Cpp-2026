/* Inspect readiness under the worker lock without consuming the result. */
#include "../src/search_worker.c"

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdio.h>

static const DWORD test_timeout_ms = 5000;
static HANDLE checkpoint_reached;
static HANDLE continue_search;

static void wait_for_event(HANDLE event)
{
    assert(WaitForSingleObject(event, test_timeout_ms) == WAIT_OBJECT_0);
}

static void search_checkpoint(void)
{
    assert(SetEvent(checkpoint_reached));
    wait_for_event(continue_search);
}

AiResult ai_search(const Game *position, Difficulty difficulty, AiCancelled cancelled, void *context)
{
    search_checkpoint();
    if (difficulty == HARD) {
        assert(cancelled(context));
        /* Return a legal move even though the worker cancelled this request. */
        search_checkpoint();
        return (AiResult){ .move = { 0, 0 } };
    }
    assert(!cancelled(context));
    assert(position->count == 1);
    assert(position->cells[7][7] == BLACK);
    return (AiResult){ .move = { 6, 7 } };
}

static void wait_for_result(SearchWorker *worker)
{
    const ULONGLONG deadline = GetTickCount64() + test_timeout_ms;
    for (;;) {
        EnterCriticalSection(&worker->lock);
        const bool ready = worker->ready;
        LeaveCriticalSection(&worker->lock);
        if (ready) return;
        assert(GetTickCount64() < deadline);
        Sleep(1);
    }
}

static Game game_after_opening(void)
{
    Game game;
    game_reset(&game, BLACK);
    assert(game_play(&game, (Move){ 7, 7 }));
    return game;
}

static void test_cancel_ready_result(void)
{
    SearchWorker *worker = search_worker_create();
    assert(worker);
    const Game game = game_after_opening();
    search_worker_submit(worker, &game, EASY);
    wait_for_event(checkpoint_reached);
    assert(SetEvent(continue_search));
    wait_for_result(worker);

    search_worker_cancel(worker);
    uint64_t request;
    AiResult result;
    assert(!search_worker_poll(worker, &request, &result));
    search_worker_destroy(worker);
    puts("Cancellation invalidates a completed, unread result.");
}

static void test_cancel_in_flight_result(void)
{
    SearchWorker *worker = search_worker_create();
    assert(worker);
    Game game = game_after_opening();
    uint64_t old_request = search_worker_submit(worker, &game, HARD);
    wait_for_event(checkpoint_reached);
    search_worker_cancel(worker);
    assert(SetEvent(continue_search));
    wait_for_event(checkpoint_reached);

    uint64_t new_request = search_worker_submit(worker, &game, EASY);
    assert(old_request != new_request);
    game_reset(&game, BLACK);
    assert(SetEvent(continue_search));

    /* The old search has returned and the replacement is held before publishing. */
    wait_for_event(checkpoint_reached);
    uint64_t request;
    AiResult result;
    assert(!search_worker_poll(worker, &request, &result));
    assert(SetEvent(continue_search));
    wait_for_result(worker);
    assert(search_worker_poll(worker, &request, &result));
    assert(request == new_request);
    assert(result.move.row == 6 && result.move.col == 7);
    assert(!search_worker_poll(worker, &request, &result));

    search_worker_destroy(worker);
    puts("A late move is discarded, and the replacement uses its own snapshot.");
}

int main(void)
{
    checkpoint_reached = CreateEventW(NULL, FALSE, FALSE, NULL);
    continue_search = CreateEventW(NULL, FALSE, FALSE, NULL);
    assert(checkpoint_reached && continue_search);

    test_cancel_ready_result();
    test_cancel_in_flight_result();

    CloseHandle(continue_search);
    CloseHandle(checkpoint_reached);
    return 0;
}
