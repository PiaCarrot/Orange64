include Makefile
N64_TOOLFLAGS := --toc --title "IW Stage QA"
build/stage_budget.o: tests/stage_budget.c
	@$(CC) -c $(CFLAGS) -o $@ $<
build/coach_views.o: tests/stage_budget.c
	@$(CC) -c $(CFLAGS) -DIW_COACH_VIEWS -o $@ $<
CoachViews.z64: build/field.dfs
build/CoachViews.elf: build/coach_views.o $(filter-out build/main.o,$(OBJ))
StageBudget.z64: build/field.dfs
build/StageBudget.elf: build/stage_budget.o $(filter-out build/main.o,$(OBJ))
