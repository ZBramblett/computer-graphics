#include <cuda_runtime.h>
#include <iostream>



int main(){
    if (cudaFree(0)){
        std::cout << "Failed!" << std::endl;
    } else {
        std::cout << "Success!" << std::endl;
    }
    return 0;
}


