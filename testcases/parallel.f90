program parallel_loop
  implicit none
  integer :: i
  integer, parameter :: n = 10
  real :: a(n), b(n), c(n)

  do i = 1, n
    c(i) = a(i) + b(i)
  end do

  print *, "Parallel loop completed"
end program parallel_loop
