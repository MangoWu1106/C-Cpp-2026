#define main gobang_main
#include "../src/main.c"
#undef main

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdio.h>

/* Supply exact request IDs to the game's normal result consumer. */
struct SearchWorker {
    uint64_t request;
    uint64_t result_request;
    Move move;
    int cancellations;
};

SearchWorker *search_worker_create(void)
{
    return calloc(1, sizeof(SearchWorker));
}

void search_worker_destroy(SearchWorker *worker)
{
    free(worker);
}

uint64_t search_worker_submit(SearchWorker *worker, const Game *game, Difficulty difficulty)
{
    (void)game;
    (void)difficulty;
    return ++worker->request;
}

void search_worker_cancel(SearchWorker *worker)
{
    ++worker->request;
    ++worker->cancellations;
}

bool search_worker_poll(SearchWorker *worker, uint64_t *request, AiResult *result)
{
    if (!worker->result_request) return false;
    *request = worker->result_request;
    *result = (AiResult){ .move = worker->move };
    worker->result_request = 0;
    return true;
}

static void test_cancel_action(UiCommand command, UiConfirmation confirmation)
{
    SearchWorker worker = {0};
    App app = { .screen = UI_MENU, .player = BLACK, .difficulty = NORMAL, .worker = &worker };
    handle_action(&app, (UiAction){ .command = UI_START });
    handle_action(&app, (UiAction){ .command = UI_PLACE, .move = {7, 7} });
    advance_ai(&app);
    const uint64_t old_request = app.ai_request;
    assert(old_request);
    const int cancellations = worker.cancellations;

    handle_action(&app, (UiAction){ .command = command });
    if (confirmation != UI_CONFIRM_NONE) {
        assert(app.confirmation == confirmation);
        assert(app.ai_request == old_request && worker.cancellations == cancellations);
        handle_action(&app, (UiAction){ .command = UI_CONFIRM });
    }
    assert(worker.cancellations == cancellations + 1);
    assert(app.ai_request == 0);
    if (command == UI_RETURN_MENU) {
        assert(app.screen == UI_MENU);
        handle_action(&app, (UiAction){ .command = UI_START });
    }
    assert(app.screen == UI_MATCH && app.game.count == 0);

    handle_action(&app, (UiAction){ .command = UI_PLACE, .move = {7, 8} });
    advance_ai(&app);
    const uint64_t new_request = app.ai_request;
    assert(new_request && new_request != old_request);

    /* The old move is legal in the new position, so only its ID rules it out. */
    const Move old_move = {0, 0};
    assert(game_can_play(&app.game, old_move));
    worker.result_request = old_request;
    worker.move = old_move;
    advance_ai(&app);
    assert(worker.result_request == 0);
    assert(app.game.count == 1 && app.game.cells[old_move.row][old_move.col] == EMPTY);
    assert(app.ai_request == new_request);

    worker.result_request = new_request;
    worker.move = (Move){6, 8};
    advance_ai(&app);
    assert(app.game.count == 2 && app.game.cells[6][8] == WHITE);
    assert(app.ai_request == 0);
}

int main(void)
{
    test_cancel_action(UI_UNDO, UI_CONFIRM_NONE);
    test_cancel_action(UI_RESTART, UI_CONFIRM_RESTART);
    test_cancel_action(UI_RETURN_MENU, UI_CONFIRM_MENU);
    puts("Undo, restart and return-to-menu reject old AI moves after cancellation.");
    return 0;
}
