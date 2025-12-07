import asyncio 
from concurrent.futures import ThreadPoolExecutor
import time 


async def  producer (loop, data_queue):

    for  i in range(5) :

        item = f"data from thread  {i}"
        print(f"{item}")
        loop.call_soon_threadsafe(data_queue.put_nowait,item)
        time.sleep(0.1)


async def consumer_in_asyncio(data_queue) :
    for _ in range (5) :

        item = await data_queue.get()
        print(f"consuming data {ite}")

        data_queue.task_done()


async def main():
    loop = asyncio.get_running_loop()
    executor = ThreadPoolExecutor(max_workers=1)
    data_queue = asyncio.Queue()

    # Run the producer in a ThreadPoolExecutor
    producer_task = loop.run_in_executor(executor, producer, loop, data_queue)

    # Run the consumer in the asyncio event loop
    consumer_task = asyncio.create_task(consumer_in_asyncio(data_queue))

    await asyncio.gather(producer_task, consumer_task)
    await data_queue.join() # Wait for all items to be processed
    executor.shutdown(wait=True)

if __name__ == "__main__":
    asyncio.run(main())