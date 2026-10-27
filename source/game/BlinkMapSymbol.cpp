// game/BlinkMapSymbol.cpp -- C# source: re/cs_out/Assembly-CSharp/BlinkMapSymbol.cs
#include "game/BlinkMapSymbol.hpp"

void BlinkMapSymbol::SetParameter(MenuPort::Param prm) {
  int length = prm.Length();
  MeshFilter* meshFilter = gameObject->AddComponent<MeshFilter>();
  Mesh* mesh = OwnMesh(meshFilter);
  MeshRenderer* meshRenderer = gameObject->AddComponent<MeshRenderer>();
  std::vector<Vector3> array((size_t)length << 2);
  std::vector<int> array2((size_t)length * 6);
  const int array3[6] = { 3, 1, 0, 2, 1, 3 };
  gameObject->layer = 8;
  int num = 0, num2 = 0;
  for (int i = 0; i < length; i++) {
    float num3 = (float)(prm[i] & 0xFF) * 1.7578125f;
    float num4 = (0.f - (float)((prm[i] >> 8) & 0xFF)) * 1.7578125f;
    for (int num5 : array3) array2[num2++] = num + num5;
    array[num++].Set(num3, 0.f, num4 - 4.f);
    array[num++].Set(num3 + 4.f, 0.f, num4 - 4.f);
    array[num++].Set(num3 + 4.f, 0.f, num4);
    array[num++].Set(num3, 0.f, num4);
  }
  mesh->vertices = array;
  mesh->SetTriangles(array2);
  mesh->RecalculateBounds();
  meshRenderer->setMaterial(m_mat = new Material(Shader::Find("Custom/SmallMapSymbol")));
  m_mat->color = Color::red;
  m_uol.Adds(meshFilter, mesh, meshRenderer, m_mat);
}

void BlinkMapSymbol::Update() {
  Color color = m_mat->color;
  color.g += Time::deltaTime * m_blinkRate;
  if (color.g < 0.f) { m_blinkRate = 0.f - m_blinkRate; color.g = 0.f; }
  else if (color.g > 1.f) { m_blinkRate = 0.f - m_blinkRate; color.g = 1.f; }
  m_mat->color = color;
}
