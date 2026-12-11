#include <cuda_runtime.h>
#include "Exception.h"

#include <iostream>



int main(){

    CUDA_CHECK();
    std::cout << "Success!" << std::endl;

    return 0;
}


