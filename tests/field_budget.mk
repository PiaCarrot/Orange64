include Makefile
N64_TOOLFLAGS := --toc --title "IslandWalker Field"
build/field_budget.o: tests/field_budget.c build/scene.o
	@$(CC) -c $(CFLAGS) -O3 -o $@ $<
build/coast_budget.o: tests/field_budget.c build/scene.o
	@$(CC) -c $(CFLAGS) -O2 -fno-ipa-cp-clone -DIW_COAST_TEST -o $@ $<
CoastBudget.z64: build/field.dfs
build/CoastBudget.elf: build/coast_budget.o $(filter-out build/main.o build/scene.o,$(OBJ))
FieldBudget.z64: build/field.dfs
build/FieldBudget.elf: build/field_budget.o $(filter-out build/main.o build/scene.o,$(OBJ))
