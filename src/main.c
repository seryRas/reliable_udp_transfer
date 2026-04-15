#include "main.h"
#include "parser.h"


int main(int argc, char *argv[]) {
    data inputs = {0};
    int result = parseInputs(argv, argc, &inputs);

    
    return result;
}