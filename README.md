# ZERO

![Repo views](https://komarev.com/ghpvc/?username=kingMonkeh-ZERO&label=Repo%20views&color=blue&style=flat)

A software 3D renderer built from scratch in C++. No GPU graphics APIs, every triangle is rasterized on the CPU, with features like back-face culling, a Z-buffer, near-plane clipping, Blinn-Phong lighting, texture mapping, smooth shading, multithreading, and SIMD optimizations. In the future I hope to further optimize as well as support other rendering techniques such as shadow mapping, point lighting, gouraud shading, etc.

The rest of this README walks through how it was built, step by step.

<details>
<summary><strong>Local Development Build Commands</strong></summary>

`ENABLE_BENCHMARKING` defaults to `OFF`, it records extra stats like triangles and pixels, useful for seeing work done but has performance overhead.

Debug Build
```
cmake -S . -B build -DENABLE_BENCHMARKING=OFF

cmake -S . -B build -DENABLE_BENCHMARKING=ON

cmake --build build --config Debug

.\build\Debug\ZERO.exe
```

Release Build
```
cmake -S . -B build -DENABLE_BENCHMARKING=OFF

cmake --build build --config Release

.\build\Release\ZERO.exe

.\build\Release\ZERO_Benchmark.exe

```

Enscripten WebASM Build

```
cd emsdk

emsdk_env.bat

emcmake cmake -S . -B build-wasm -G Ninja

cmake --build build-wasm

emrun --no_browser --port 8000 build-wasm/ZERO.html

```

</details>

## My Learning

This section documents my journey building ZERO, starting from drawing a single pixel and working up to a textured, lit, multithreaded renderer.

### First Steps

To begin I had to set up a basic window in SDL2 which was pretty simple. 

After that I was introduced to the concept of a framebuffer, pretty much it's a 1D array of pixels that represents the space you want to draw on, which in my case was the entire window.

After finishing my basic framebuffer, I then had to dump its information into SDL2's API to draw pixels on the screen. I.e. the framebuffer stores the pixel information, SDL2 just draws the pixels.

The first challenge was drawing a triangle... The idea is if I'm given the 3 points of my triangle, how do I know which points lie inside? It turns out there's a neat 2D cross product trick that can be used to figure out which side of a line a point lies on. Using this on the three edges of the triangle you can figure out whether or not a point lies inside or outside the triangle. There's some extra checks you need to do concerning direction semantics but I will not get too into detail on that.

All that's important is that triangles have special properties in both 2D and 3D space that other N-gon shapes do not have which make them the optimal choice when rendering. As a thought experiment, suppose you're given the N vertices of a N-gon shape, does the order in which you connect the vertices matter if your end goal is to redraw the original shape? How many other vertices at max can one vertex connect to?

<img width="1592" height="926" alt="image" src="https://github.com/user-attachments/assets/4a7588c4-8bf4-40f9-8501-25a148730319" />

### Moving to 3D

With the 2D triangle out of the way, I started trying to bridge the gap between 2D and 3D.

The first thing I had to set up was the concept of 3D space, to do this I built out a basic Vec3 class which can represent both 3D points and 3D vectors. Afterwards I created a mini cube object in main just for testing purposes.

How do we start seeing 3D objects? Well how do we see stuff in real life? Through our eyes, or through a camera if you're a computer. Understanding the camera was pretty cool, basically in a real camera, all the light rays funnel through a tiny pinhole and reflect off the inside of the camera to create an inverted image on the image plane. Instead of doing all that just to flip it at the end, computer graphics just decides to move the image plane in front of the camera hole which produces an upright image. So instead you need to answer the question, for every edge connecting the camera hole and a 3D point I want to render, where does it intersect within the image plane?

For now I decided to keep things simple by creating a fixed camera at the origin, this made the math a lot easier. After computing the intersection points we then had to map the image plane to our actual viewport. This is basic recentering since the image plane was centered at (0, 0) where as my viewport had (0, 0) at the top left.

All that was left was to test whether I could see my test cube,

<img width="1581" height="916" alt="image" src="https://github.com/user-attachments/assets/8f4e0145-5b01-466a-b299-9b8b5dcbbc2d" />

### Visibility

While it's not obvious in the image above, we are currently drawing all sides of the triangle, even though in practice, you wouldn't be able to see the back of the cube. This leads us to some insights on how we can optimize our rendering and how we can avoid drawing some triangles entirely.

We now discuss back-face culling, imagine a closed object like a cube. If you think about the surface of each face, consider a vector pointing outwards from each face of the cube. This is kinda like the diretion light will reflect off the surface. It follows that if the light is reflecting in the opposite direction of our camera, it will never reach, so we shouldn't render faces of the cube that are back facing.

Note: The light analogy is not entirely correct since normal vectors depend purely on the ordering of vertices, but I find it helpful to reason about

How do we tell if a face is facing the general direction of our camera? We begin by taking the cross product of AB and AC in our triangle ABC. This will give a perpendicular vector which we will consider as the vector pointing out of the surface. Note that this depends on the ordering vertices ABC, correct 3D model formats will ensure that the triangles provided follow a correct convention so that when we take cross products, the vector returned is pointing in the direction of the surface.

Afterwards we then compare this normal vector to the vector from the triangle to our camera by taking their dot product. If they are similar facing, ie difference in their angle is less than 90 degrees, then we say it is facing our camera, otherwise it is generally pointing away from our camera and we can skip drawing it.

After implementing our basic back-face culling, my cube which is comprised of 12 triangles only renders 4 triangles and culls the other 8!

Sample code snippet at the time of testing:

```
    int culled = 0;
    for (int i = 0; i < 12; i++) {
        Vec3 a = vertices[triangles[i][0]];
        Vec3 b = vertices[triangles[i][1]];
        Vec3 c = vertices[triangles[i][2]];

        if (isBackFacing(a, b, c, cameraPosition)) {
            culled++;
            continue;
        }

        Vec2 p1_projected = camera.project(a, window_width, window_height);
        Vec2 p2_projected = camera.project(b, window_width, window_height);
        Vec2 p3_projected = camera.project(c, window_width, window_height);

        framebuffer.drawTriangle(p1_projected, p2_projected, p3_projected, red);
    }

    std::cout << "Culled triangles: " << culled << '\n';
```

The output:

```
Culled triangles: 8
```

### Detour: Creating Scenes

At the time of writing, I was manually creating a cube in main by defining all of its vertices and defining each triangle that connected the vertices. This worked but it was very hard to add more cubes and easily transform/rotate them, instead it was time to abstract things a bit, to support the rendering of arbitrary objects. To this end we now consider scenes.

Suppose I want to render a bunch of different objects, how do i represent each object in a way that my renderer can calculate them all without caring about the objects itself? The idea is to create a SceneObject, a SceneObject tells information on its position and rotation, it also holds the underlying mesh. A mesh is essentially the representation of the object we are trying to render. It is primarily composed of the list of vertices, and the triangles that connect those vertices. The mesh describes the underlying shape, whereas the SceneObject dictates where the shape will be rendered in the scene and how it will be scaled. Ie a big cube and a small cube are both cubes, they share an underlying cube mesh, but their positions and transformations may be different afterwards.

With that, a scene is simply a collection of SceneObjects, all the renderer cares about is that it accepts triangles, it doesnt need to know anything else.

### Seeing through walls?

You might've noticed by now that even with back-face culling, that we might still see some triangles that we shouldn't, what sort of case is this? Consider the following rendering of 3 cubes spaced apart, I color each triangle differently for illustration purposes

<img width="1551" height="882" alt="image" src="https://github.com/user-attachments/assets/d7c5583e-afe4-4634-95d5-29ff3504ba4c" />

Now look what happens when we put all 3 of them side by side, i.e. the middle cube should be hiding the side faces of the other cubes based on perspective.

<img width="1315" height="757" alt="image" src="https://github.com/user-attachments/assets/eb004826-c7f2-49a5-be23-8f81cb1d4de3" />

Uh oh, seems as though we are able to see through the middle cube and see the sides of the left and right cube. This is what we will work on fixing next!

Think about two triangles fighting over a pixel, it follows that whichever triangle is closer to the camera should get priority. This is the idea behind a Z buffer, essentially we will extend our framebuffer to also store the depth of the point in 3D space  being drawn at a specific pixel, it follows then that we can only draw on a pixel if the incoming depth is closer than what was previously drawn there.

How do we calculate depth? The first thing we need to learn is barycentric coordinates, essentially suppose we know a point P is inside a 2D triangle ABC, then we note that P can be represented as a linear combination of the A + u(B - A) + v(C - A).

We can expand this equation to get:

P = (1 - u - v)A + uB + vC

If we let a = (1 - u - v), b = u, c = v

Then we have that

P = aA + bB + cC

These are called barycentric coordinates. Essentially, we're representing a point inside a triangle as a weighted combination of its three vertices. One interesting property is that these weights will always add up to 1, which follows directly from how we defined them

a + b + c = (1 - u - v) + u + v = 1

The cool part is that we can use our existing edge functions to calculate the barycentric coordinates of each pixel using the three projected vertices. This tells us where the pixel lies relative to the triangle in 2D screen space. However, we can't directly use these values to get the original 3D depth. This is because perspective projection distorts distances, ie a point halfway along a 3D edge doesn't necessarily appear halfway along its projected 2D edge.

We therefore need to account for perspective when converting our 2D barycentric coordinates into their 3D equivalents. After some complicated math, we get the following depth formula:

P.z (3D) = 1 / (
a / A.z + 
b / B.z + 
c / C.z
)

Here, a, b, and c are our 2D screen-space barycentric coordinates, while A.z, B.z and C.z are the original depths of the triangle's 3D vertices. With this we can now calculate the depth of any pixel covered by a triangle without needing to reconstruct its full 3D position.

After implementing we can see it's working!

Before (drawing on top of each other):

<img width="1290" height="652" alt="image" src="https://github.com/user-attachments/assets/6beff95a-3a3c-433a-a22f-aad2f9995644" />

After (Middle cube gets depth priority):

<img width="968" height="521" alt="image" src="https://github.com/user-attachments/assets/223dacff-796b-49f6-b1a7-ff487026ac9f" />

### Another detour: Camera movement

Currently everything has been built with a fixed camera at (0, 0, 0) facing in the positive Z direction. But obviously as people we move around and see stuff from different angles, so our camera should be able to move as well.

The first question that comes to mind, is if our camera is now in a different position, potentially facing in different directions as well, then how do we tell what objects the camera can see? Well it turns out the answer is much simpler than we thought, instead of trying to do all the calculations directly assuming the camera is in an arbitrary position, we can instead claim that the origin is wherever the camera is curretly. More specifically we mark wherever the camera is as the origin of the camera space, which is different from the original world space of our scene. Afterwards, we assume the camerea is facing in the positive Z direction in camera space. It follows then that in camera space, our camera could function the exact same way it functions currently with a fixed camera.

Now the question is, how do know where the objects will be in camera space? I.e. how do we map objects in our scene from world space to camera space? Well the answer is surprisingly simple, for raw position differences, we can just translate all world objects to match correctly in our camera space. For rotations the idea is quite similar, imagine youre facing a box, and then you turn left, one way to interpret this is you turned left from the box, another way is that the box had turned right from you. It follows then that if we use the second interpretation, then if we fix our camera is rotated however much left, then we can just keep our camera still and rotate the box however much right. This is the idea of inverse rotations. After performing all such operations, we should now have a camera space where our camera is functionally the same as our original fixed camera, and the objects in the world have been mapped accordingly. 

Note: we do not actually move the objects in world space. We make a copy of the world space and we transform the copy to achieve our camera space for rendering purposes.

After adding in some basic camera movement and rotation using delta time approach (ie speed depends on total time elapsed rather than the # of frames rendered). We are now able to move around our scene!

https://github.com/user-attachments/assets/cec2cfaf-9e16-4449-9178-f5862d79a9b1

### Near-Plane Clipping

If you paid attention to the video, you might have noticed that whenever I got too close to the cube or when I went inside it, the screen just became a mess of triangles. This is because currently I draw all triangles whose surface is facing the camera, that includes triangles that are behind us as well (I didn't show it but if you just turn around 180 from the cubes, they will render on your screen even though you're facing away from them). 

A simple solution you may think of is to just remove all triangles who are behind us. But there is a special case worth considering. Suppose there is a triangle who is partially behind the camera, i.e. it it has a vertex in front of the camera and behind the camera. It follows we should only see part of the triangle in this case.

To this end, we introduce a near-plane, similar to our image plane, we add another plane who's very close to the camera, i.e. z = 0.1. And the idea is that anything that goes behind this plane gets clipped. Let's now consider the idea of the partially clipped triangle. It follows that if its partially clipped, it either has 1 or 2 vertices infront of the near-plane.

If it only has 1 vertex infront of the near plane, this case is simple, after clipping it at the near-plane, it will just produce a new, but smaller triangle. On the other hand, if there are 2 vertices in front of the plane, after clipping we will end up with a quadrilateral! In this case we must break it up back into triangles which our renderer supports, thankfully this case is not too bad since we cut across the diagonal. We note that the order of the vertices of the new triangles we return is important due to the winding directions we discussed earlier when performing triangle rasterization and back-face culling.

With this, we are ready to implement near-plane clipping which will solve a lot of issues!

https://github.com/user-attachments/assets/04f12a25-3d79-493b-a21e-b5fd5a3dbee7

### Let there be light

So far all the cubes we have been looking at looked pretty flat, mainly because there is no lighting...

To this end, we now attempt to implement lighting, to start simple I implemented Lambertian lighting with directional light and flat shading. What is Lambertian lighting you might ask? It makes a key assumption that light is diffuse, that is when light hits a surface, it assumes the light will then reflect equally in all directions.

Think about a flashlight, if you shine it straight at a wall, it will be very bright on a small area, on the other hand, if you tilt your flashlight, it will light up more of the wall, but the light is spread out more and not as intense. This is precisely what we will calculate to determine the intensity of light. Consider the normal vector of our surface, then consider the ray of light hitting our surface, we want to know the ratio, ie for a given amount of surface area, how much light will hit it? With some math it turns out this is equivalent to the dot product of the normal vector and the light vector. If you are interested in the math, I highly recommend watching this video: https://www.youtube.com/watch?v=xoLpDLeiAlU

With this in mind, we now have the intensity of light. We now assume the existence of directional light, ie just assume there is some extremely powerful light that sends all of its light rays in the same direction, kinda like the sun since it is so far from us. Lastly, we also assume flat shading, ie you assume the intensity of light is the same for all the points on a triangle, which is why we only needed the triangles normal. This is not the most realistic and is probably what you see in old school video games.

With all this in mind, let's see the results!

<img width="867" height="543" alt="image" src="https://github.com/user-attachments/assets/679bd5f9-d6ae-481d-8aa0-55a70c6a7bfc" />


### Ambient Lighting

You might have noticed in the video that any cube face that was not facing the light was pitch black. While it is correct under our current lighting model, it's obviously not something you really see in real life, this is because light in real life would reflect off the cube, onto the walls, and back onto each other, giving every face a little bit of light. One way to fix this is to simulate every ray of light, this is actually the idea of ray tracing! Sadly we do not have that much compute, so a more scuffed idea is to implement an ambient light, which is essentially a global light that is applied to every surface, it will obviously not be very powerful since we just want enough to get rid of the akward pitch black faces.

By updating our light calculations to also include the color and intensity of our ambient light, we now have a slightly less akward scene! (I also took the time to add a basic FPS counter, you can see our FPS isn't the best but we will deal with that later)

https://github.com/user-attachments/assets/75a29613-69e9-46be-ace1-9b371017d6bd

### sRGB to Linear Color Space

For reference I made the ambient lighting intensity 12% for the demo video but we can see that the faces are still quite dark. This was something that was bugging me, it turns out that it had to do with the way we stored color. When building the concept of a pixel, we used the well known sRGB (s stands for standard), but it turns out that sRGB isn't "linear". That is (255, 255, 255) * 0.5 = (127, 127, 127) is not half as bright, it is approximately 21.2% as bright. This is because we as humans do not perceive light linearly, and sRGB is designed to account for human visual perception and the characteristics of displays, rather than to represent light intensity linearly. To fix this issue, we will have to convert our colors into a linear color space, perform our lighting calculations, and then convert the linear color space back into sRGB that we can use for our final display.

I highly recommend reading https://learnopengl.com/Advanced-Lighting/Gamma-Correction, it is very interesting and also provides a really nice chart to explain why we need a linear color space when performing our lighting calculations.

Testing out the new changes using the same ambient lighting intensity of 12% we now get:

https://github.com/user-attachments/assets/f4f6001b-fff1-4ce3-a952-ecdcfe7c3f00

### Loading a real model!

After a lot of work, we are finally able to load a model and look at it! For this I use this Poro model I [found](https://www.printables.com/model/220234-league-of-legends-poro/files)

https://github.com/user-attachments/assets/ddfc7f22-90a5-45e2-8519-d5e8116a2b65

One thing you might have noticed is that whenever we get close to the model, it starts getting really laggy (33fps -> 10fps). This is mainly because of the fact that whenever we get close to an object, the triangles appear bigger and thus we must draw more pixels onto the screen, every additional pixel means more and more computation which is costly. For this reason we will now go on a detour to implement some optimizations along with some benchmarks.

### Detour: Optimizations

From our previous observation, it seems that a lot of lag is occuring because we are doing a lot of work for each pixel in each triangle. Since we are computing 1000000+ pixels on any given frame, the work done at every pixel matters a lot. The first thing that we can improve is our computation of the edge functions. Currently for each pixel we calculate the edge functions with respect to all 3 sides of the triangle to determine whether or not the pixel lies inside the triangle or not. Let's look at our current edge function

```
static int edgeFunction(
  int ax, int ay,
  int bx, int by,
  int px, int py
) {
  // Vector AB
  int AB_x = bx - ax;
  int AB_y = by - ay;
  // Vector AP
  int AP_x = px - ax;
  int AP_y = py - ay;
  return AB_x * AP_y - AB_y * AP_x;
}
```

With a little bit of mathematical rearrangement, we note that `edgeFunction(..., px + 1, py) = edgeFunction(..., px, py) - AB_y`

Similarly we note that `edgeFunction(..., px, py + 1) = edgeFunction(..., px, py) + AB_x`

Note: AB here is with respect to the A and B passed to the function, for a triangle this means AB can refer to any of the 3 triangle sides

In other words, when processing the next pixel, we can reuse our current pixel edge function result and perform 1 arithmetic operation instead of all the edge function math opearations (We note AB_y and AB_x can be precomputed for each triangle since it does not depend on pixel P).

With the changes implemented, we run it again using the same model

https://github.com/user-attachments/assets/4e49057f-32c8-41ed-b508-c0fc6361fd73

From the video we can see that not only did our starting framerate go up from 33fps -> 36fps, our min framerate when near the poro jumped from 10fps -> 15fps which is a 50% increase from such a small change.

### Blinn-Phong Lighting

Although performance isn't the greatest, it's good enough. We now return to adding more features. One thing you might have noticed in the demo videos is that while the triangles are now each receiving different lighting levels, it's missing something realistic that we see in our day to day life. It's missing highlights!

We now think about how highlights work in real life. Suppose our surface is a perfectly reflective mirror, this means that the way the light hits our mirror must reflect symetrically. It follows then that if this reflected ray hits our eyes the spot will be very bright and give that shiny point. If we think about this mathematically, that's equivalent to see how small the angle is between the reflected light vector and the vector pointing towards our camera. This is in fact the intuition of Phong shading. However another approach which may be slightly less intuitive is Blinn-Phong shading.

The idea in this case is that we don't actually calculate the reflected ray. Instead think about the case when you would see a shiny spot. This means that the reflected ray is extremely close to the direction to the camera. In other words, the incoming light vector and the camera direction vector would be symmetrical about the surface normal vector. Now consider the halfway vector between the incoming light vector and camera direction vector. In this case it should be similar to the surface normal vector. Therefore we note that comparing the reflected ray vector to the camera direction vector is similar to comparing the halfway vector of incoming light and camera direction against the surface normal vector. This is the approach we will be going with as it's slightly less computation and also avoids some the weird looking edge cases of phong. If you are interested I recommend reading [this](https://learnopengl.com/Advanced-Lighting/Advanced-Lighting)

<img width="453" height="322" alt="image" src="https://github.com/user-attachments/assets/0b2035a5-b731-4dc7-889d-e20cc0e557ee" />

H is the halfway vector. Credit to Learn OpenGL for the illustration.

After implementing everything, our Poro model is shiny now!

<img width="1587" height="881" alt="image" src="https://github.com/user-attachments/assets/71a2b803-146d-414d-b50d-3cd586b075b2" />

### My app is too slow... Multithreading

As you can guess the renderer is not very fast. Currently we average around 30fps and in worst cases we get to 15fps. To fix this I've decided to implement multithreading in hopes of better performance.

Idea 1: Give each thread its own triangle

While this seems like a pretty reasonable choice, we realize it's not the best choice. The main reason is that when drawing two triangles, they may want to draw on the same pixel. In other words they might clobber each other's work. To fix this we could implement something like a mutex, but then that would mean that threads would have to wait on each other which isn't very efficient.

Idea 2: Split the screen into sections, give each section its own thread

We note in this approach, we successfully avoid threads clobbering each other's work since each thread has its own unique non overlapping section on the screen, so they could never touch each other's pixels. 

What does a thread and a given tile need to know? The triangles that will fall into this tile specifically. Therefore instead of immediately drawing a triangle like before, we will instead compute which tiles it falls into and add the triangle to all those tile bins accordingly.

Afterwards we spin up however many threads, each thread will continuously grab at whatever tiles remain. For a given tile, it can look at the tile bin for which triangles it needs to draw and draw them all.

Here is a demo result! (I added some extra debugging info so we can see that's happening, MT stands for multithreading enabled)

https://github.com/user-attachments/assets/377bdaba-4821-4418-9113-c4a35befb63e

### I hate benchmarking...

From the video we can see that our framerate remains relatively stable at 30fps regardless of how many pixels we render which is a good sign. But how goood is it compared to our baseline? To this end I took it upon myself to implement some benchmarking.

Attempt #1 (Failed):

Build a benchmarker that measures a bunch of stats every frame and writes them to some file. Implemented a keybind B to begin recording to log file and click B again to stop recording. While this worked, it had felt too tightly coupled to my rasterizer, i.e. i was literaly just inject line upon line into the renderer. Also benchmarking itself has its own overhead that I hadn't thought about which was making me tweak out. Also, repeatability??? I'm just walking around and seeing the benchmark logs. We need something a bit more standardized. While what I have built is definitely useful for seeing stats, it is not exactly what we need if our main goal is merely testing performance.

Attempt #2:

Clearly as I moved the camera myself, it made it hard to reproduce. Instead what if I just kept my camera still? But then how would I test far vs close? Well just make more static scenes, each representing a specific type of scenario. This is the intuition behind our second approach. Imagine we had some sort of benchmark runner, which accepted a list of multithreading settings and a list of scenes to render. It would just try every combination of the two, i.e. render each scene with each rendering config one by one and record the results to a file. This way every config renders the same thing, and we are able to fairly compare the performance of each config. For measurements, we will mainly just count frame time and compute statistics off of it.

Test Scene #1: Many Objects

<img width="1601" height="932" alt="Screenshot 2026-12-15 140849" src="https://github.com/user-attachments/assets/32c127f5-edf1-443a-94d9-e3c53532328b" />

Test Scene #2: High Poly (Poro model has around ~2000 triangles)

<img width="1597" height="933" alt="Screenshot 2026-12-15 142031" src="https://github.com/user-attachments/assets/12d38535-8418-47e0-af91-229081c9e189" />

Test Scene #3: Close Up (Looks goofy)

<img width="1601" height="942" alt="Screenshot 2026-12-15 142057" src="https://github.com/user-attachments/assets/c4a1d7f9-069b-4c31-9371-5f8bc227dff9" />

After running benchmarking stats for them all, the results can be seen under `benchmarks/benchmark_1.csv`

Observing the results we can see that multithreading in general gives substantially faster rendering times. It is interesting to note that more threads does not automatically mean faster, as we can see the frame times begin to plateau with 16 threads. In the best case we can see upwards of x2.51 speed up in FPS. In general it seems as though 8 threads with tile size 64x64 seems to be performing well.

### My models look strange?

Currently my Poro model is completely red, the reason for this is that I am manually assigning a base color to each triangle. But the reality is that the model file I load in should contain information about the coloring of the triangles. Sadly my current Poro model doesn't support this since it's an STL file meant for 3D printers that don't really care about coloring. Thus I have decided to switch to .glb files, these contain both the triangle information as well as textures. Textures are basically flat 2D images, and our goal will be to map the 2D images onto the triangle to figure out how to color the model correctly.

To this end we have to build a .glb loader to convert a .glb file into our internal 3D model system. One thing I ended up having to do was refactor our current SceneObject implementation since for a .glb model, it can be comprised of multiple "meshes" (collections of triangles + materials). Then the file tells you how to assemble the "meshes" with respect to one another via a node tree. The problem is that my current SceneObject implementation assumed that a model only had 1 mesh, so now I have switched to a Model object that can be comprised of multiple MeshInstances (Triangles + Material). Thus the GLBLoader will take the .glb file and assemble the model using the "meshes" + node tree and create a Model instance for our renderer.

### Detour: Quaternions (A good evil)

I may or may not have mentioned this, but the way I currently apply transformations to models is by using a separate function for each operation. For rotations I currently use basic Euler angles. But .glb use something called quaternions, which is this numbering system that is comprised of a scalar and 3 imaginary numbers, and through some voodoo like math, you can represent rotations in 3D space using it. Rather than applying quaternion rotations directly to every vertex, we can convert them into rotation matrices.

### Rabbit Hole: Transformation Matrices

You might wonder why we would do this. Currently, for every vertex of a model, I individually apply scaling, rotation around the X, Y and Z axes, and translation. This means that for a model containing 100,000 vertices, I am performing the exact same sequence of transformations 100,000 times, potentially recalculating the same trig functions each time.

Instead of doing this we can instead do the operations 

`M = S * Rx * Ry * Rz * T`

Where `M` is the final transformation matrix, `Rx, Ry, Rz` are the rotation matrices for each axes respectively, and `T` is the translation matrix. I.e. represent each original individual transformation as a matrix, and then we can chain them together to get our final result. That is, we can compute such a matrix once, and then just multiply it by every vertex that we want to apply all these transformations to! You would think implementing this would produce a meaninful optimization, it doesn't really... We still have to do matrix multiplication for this point, and matrices do take some effort to compute as well. Overall no significant change.

The main reason we did this is to support our .glb loader since it must deal with recursive transformations. Essentially it tells you how to assemble the triangles together via a node tree. Each node in the tree tells you how to transform the triangles with respect to the parent nodes positioning. This means before we would have to keep a list of all applied transformations, and reapply them as we went deeper into the tree. Instead using this matrix method, we can just accumulate a matrix and don't have to keep recomputing individual transformations. This will also be useful later on for other things, but that is a later issue since the refactor would be too large.

After extracting just the geometry so far and manually assembling the triangles, we have constructed our new test model, which is the Pokemon Greedent! Note that I have given it default color white for now, we will work on texture mapping next to actually read textures from the .glb file and use it to color our Greedent.

<img width="1592" height="932" alt="Screenshot 2026-12-22 151218" src="https://github.com/user-attachments/assets/dc984d53-7d06-4dfd-b08e-4b4b1b2fa36f" />

### UV Coordinates + Texture Mapping

Now that we have loaded our Greedent model geometry, we now figure out how to color it correctly. Within the .glb file there are textures, which in essence are 2D images. So we have some triangles and some 2D images, how exactly are we supposed to use them to obtain coloring? The way most renderers deal with this is called UV coordinates. In really simple terms, for every triangle we want to render, we just place that entire triangle somewhere on the 2D texture image, and it will gain the colors of whatever area it landed on. More formally, each vertex will be assigned a corresponding UV coordinate, which is essentially a 2D normalized coordinate in the 2D texture, and for every 3D triangle, there will be a corresponding UV triangle in the texture. Use the UV triangle to determine the coloring of the 3D triangle.

In simple terms, we follow the 4 step process:

1. Take a pixel in the triangle

2. Figure out its corresponding UV coordinate

3. Look up the corresponding color in the texture

4. Use that color to shade our pixel

Let us think about Step 2. Every 3D vertex has its corresponding UV coord. Remember way back when where we did near plane clipping? Yeah we have to fix that to also interpolate new UV coords when we clip against the near plane, it follows the same linear interpolation math as before. Now we have all of our triangles in 3D space and 2D projected space along with their UV coords, how do we actually figure out the UV coord of a specific pixel? Well it turns out we can reuse our old depth interpolation math to determine the 3D barycentric coordinates from the 2D barycentric coordianates, which will give us  perspective correct UV coords in our texture.

Suppose after performing Step 1 and Step 2, we get UV coords that result in non integer texture xy values, such as `x = 1.3` and `y = 2.5`? Obviously our pixels are integers only, so which pixel should we choose in this case? This is the question of sampling, the basic approach we are going to use is called nearest pixel which is how it sounds. Other more sophisticated methods include bilinear where you take a blend of all the neighboring pixels, weighing how much to take from each via distance.

After that we have the correct color and we can apply our shading, after a bunch of refactoring and voodoo math we have our result!

<img width="1593" height="932" alt="Screenshot 2026-12-23 183337" src="https://github.com/user-attachments/assets/e6c57d98-cf67-46f1-82d0-a2a0b3ff66f1" />

### Smooth Shading

Currently we compute shading per triangle, so all pixels in the same triangle share the same shading. This gives that retro old school graphics look. How do we become more realistic you may ask? Well what if instead of triangle, we computed shading per pixel? This is the idea behind Phong shading, we start by assuming that every vertex of a triangle has its own vertex normal. If it does not have one, we can compute one by take the average of the triangle normals for all triangles that the vertex is a part of. Afterwards using the same idea as we did for UV coords, we can just interpolate the normal for any pixel in the triangle using our 3D barycentric coordinates which we can plug into our existing lighting model.

After doing everything we get the following result

<img width="1597" height="895" alt="Screenshot 2026-12-24 202943" src="https://github.com/user-attachments/assets/2efb6874-0b4b-4fa4-8481-4204d40931a2" />

We can see that our framerate has hit new lows 😭

### Optimizations

In an effort to save FPS, I went down a rabbit hole of optimizations, I will briefly discuss the main ones I implemented

- To perform color correction, we used to use `std::pow()`, this is quite expensive, one way to avoid this is realizing that for sRGB to linear space, the domain is known ahead of time, i.e. we can precompute the integer values for sRGB in [0, 255]. The inverse isn't as easy however as linear can be in [0, 1]. The way to solve this is we approximate by creating a table of rougly 8192 entries sampling the true function uniformly across [0, 1]. This is kind of like calculus. While this does introduce some level of error, with 8192 entries, the max difference after converting back to sRGB is about 1, ie (255, 0, 0) vs (254, 0, 0). Practically undistinguishable to the human eye.

- Divisions are more expensive to compute than multiplication, for this reason using some clever math I was able to avoid a few divisions when interpolating depth and computing barycentric coordinates. I.e. compute an inverse once and then use it for repeated multiplications, rather than repeatedly multiply.

- Implementing a thread pool. My original threading implementation created and destroyed threads on every frame, this is not very efficient as creating threads and destroying threads creates overhead since they are usually managed by the kernel. Instead we create a pool of threads that are created once at the start and destroyed once at the end of the program. We then create a job queue that accepts tasks from our rasterizer that the threads can work on before going back to sleep instead of self destructing 

- SIMD Intrinsics, essentially we compute things 1 pixel at a time. But CPUs have special registers that can hold more than the usual 32 bit or 64 bits. For example suppose the CPU has a 128 bit register, we can write special instructions that will write data to these special registers and perform certain operations. The idea is to just jam 4 pixels into the special register, and then from there we can let the CPU compute 4 at a time. This obviously takes some rewriting and is hardware dependent but it is very useful in speeding up computationally expensive processes like lighting calculations. I ended up using SIMDE since it lets me write SIMD for one hardware specification and it will naturally translate it to other specifications once compiled. Note that SIMD provides very little advantage for scenarios such as flat shading where per pixel work is not significant. On the other hand noticable gains can be seen in Phong shading. To see benchmarks you can look at `benchmarks/benchmark_2.csv`
